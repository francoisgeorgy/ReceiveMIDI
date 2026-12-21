# Handoff : ajouter un mode « spy » à ReceiveMIDI (macOS)

## 1. Objectif

Ajouter à **ReceiveMIDI** (outil CLI JUCE de Geert Bevin, https://github.com/gbevin/ReceiveMIDI) une commande qui affiche le MIDI **envoyé par n'importe quelle application vers une destination CoreMIDI** (une sortie), sans reconfigurer l'émetteur. C'est le mode « spy » de Snoize MIDI Monitor.

Exemple d'usage visé :

```sh
receivemidi spy "Mon Synth USB" ts          # tout ce que les apps envoient à ce port
receivemidi spy                             # toutes les destinations, préfixées par leur nom
receivemidi spy-list                        # liste des destinations espionnables
receivemidi spy "IAC Bus 1" syx hex         # les filtres existants doivent fonctionner tels quels
```

Hors périmètre : mesure précise du timing, Windows et Linux (la commande doit y afficher « not supported » et sortir proprement).

## 2. Pourquoi il faut un driver

CoreMIDI ne permet pas à un client ordinaire de lire ce que d'autres clients envoient à une destination. JUCE ne le permet donc pas non plus. MIDI Monitor installe un **driver CoreMIDI** (CFPlugin chargé par le MIDIServer) qui appelle `MIDIDriverEnableMonitoring()`, reçoit une copie de chaque paquet envoyé à chaque destination, puis la rediffuse aux clients via `CFMessagePort`. On réutilise ce mécanisme.

## 3. Sources et versions examinées

| Repo | Commit examiné | Licence | Rôle |
|---|---|---|---|
| gbevin/ReceiveMIDI | `a29768f` (2026-12-05) | GPL-3.0 | Projet à modifier |
| krevis/MIDIApps | `84d0f99` (HEAD, 2026-05-12) | BSD-3 | Driver et client MIDISpy (`Frameworks/SnoizeMIDISpy/`) |
| teemow/rig-capture | `5083337` (2026-11-18) | voir son LICENSE | Exemple d'intégration du client MIDISpy dans un CLI (shim C `Sources/CSpy/`) |

Le code BSD de MIDIApps peut être intégré dans un projet GPL-3. Il faut conserver ses en-têtes de copyright et ajouter son LICENSE dans `third_party/`.

## 4. Ce qu'on reprend de rig-capture (et ses écarts avec son README)

rig-capture (`third_party/MIDISpy/README.md`, `Sources/CSpy/CSpy.c`, `Makefile`) montre la méthode minimale :

- Copier depuis MIDIApps **seulement** `MIDISpyClient.c`, `MIDISpyClient.h` et `MIDISpyShared.h`, puis les compiler directement dans le binaire. Pas de framework ni de bundle.
- `CSpy.c` utilise `#if __has_include("MIDISpyClient.h")` pour compiler un stub quand les sources ne sont pas vendorisées. On peut garder cette idée, mais pour ReceiveMIDI il est plus simple de **committer** les trois fichiers (licence BSD, ~800 lignes).
- `RigSpyStart()` crée le client, crée un port, puis appelle `MIDISpyPortConnectDestination(port, dest, (void*)(uintptr_t)dest)` sur **toutes** les destinations. Le refCon sert à retrouver la destination dans le callback. On reprend exactement cette technique.

Écarts constatés entre le README de rig-capture et son code (à ne pas reproduire aveuglément) :
- Le README parle de `MIDISpyClient.{h,m}`. Le fichier réel est **`MIDISpyClient.c`** (C pur, blocks Apple).
- Le README cite `MIDISpyInstallDriverIfNecessary()`, mais `CSpy.c` ne l'appelle pas. Cette fonction se trouve dans `MIDISpyDriverInstallation.m` et a besoin du **bundle du framework** (`com.snoize.MIDISpyFramework`) pour retrouver `MIDI Monitor.plugin` dans ses ressources. **Elle est inutilisable dans un CLI sans bundle.** Ne pas l'utiliser.
- `make install-driver` crée seulement le dossier `~/Library/Audio/MIDI Drivers` et n'installe rien.
- rig-capture se connecte aux destinations présentes au démarrage, sans gérer le hot-plug. Nous devons le gérer (voir §7.4).

## 5. API du client MIDISpy (vérifiée dans `MIDISpyClient.h`)

```c
typedef struct __MIDISpyClient * MIDISpyClientRef;
typedef struct __MIDISpyPort   * MIDISpyPortRef;
enum { kMIDISpyDriverMissing = 1, kMIDISpyDriverCouldNotCommunicate = 2,
       kMIDISpyConnectionAlreadyExists = 3, kMIDISpyConnectionDoesNotExist = 4 };

OSStatus MIDISpyClientCreate(MIDISpyClientRef *outClientRefPtr);
OSStatus MIDISpyClientDispose(MIDISpyClientRef clientRef);
OSStatus MIDISpyPortCreate(MIDISpyClientRef, MIDIReadBlock readBlock, MIDISpyPortRef *out);
OSStatus MIDISpyPortDispose(MIDISpyPortRef);
OSStatus MIDISpyPortConnectDestination(MIDISpyPortRef, MIDIEndpointRef dest, void *connectionRefCon);
OSStatus MIDISpyPortDisconnectDestination(MIDISpyPortRef, MIDIEndpointRef dest);
```

Points importants :
- `MIDISpyClient.c` contacte le driver par le `CFMessagePort` nommé `"Spying MIDI Driver"`. Il crée son **propre thread d'écoute** (pthread + CFRunLoop), et le `readBlock` est appelé sur ce thread.
- Le bloc est `CFRetain`-é par `MIDISpyPortCreate`.
- `MIDISpyClientCreate` renvoie `kMIDISpyDriverMissing` ou `kMIDISpyDriverCouldNotCommunicate` si le driver n'est pas chargé.

## 6. Prérequis machine : le driver

Stratégie retenue pour la v1 : **réutiliser le driver installé par MIDI Monitor**. L'utilisateur a MIDI Monitor 1.5.4.

1. Vérifier la présence de `~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin`. Sinon, lancer MIDI Monitor une fois : il l'installe.
2. Vendoriser les trois fichiers client depuis le **tag `MIDIMonitor_1_5_4`** de MIDIApps (commit `0982b7e`) plutôt que depuis HEAD, pour que le protocole client/driver corresponde au driver installé.
3. Si `MIDISpyClientCreate` échoue, afficher un message clair sur stderr, par exemple : `Spy driver not found. Install/launch MIDI Monitor once (it installs ~/Library/Audio/MIDI Drivers/MIDI Monitor.plugin), then retry.` Puis sortir en `EXIT_FAILURE`.

Hors v1 (à documenter seulement) : livrer un driver propre à ReceiveMIDI. Il faudrait recompiler le driver de MIDIApps avec un autre nom de plugin, un autre UUID de factory, un autre identifiant de bundle **et** un autre nom de message port, des deux côtés : `kSpyingMIDIDriverPortName` dans `MIDISpyClient.c` et le nom correspondant côté driver. Sans ça, il entre en conflit avec celui de MIDI Monitor (MIDIApps mentionne l'erreur « More than one bundle with the same factory UUID »). Le bundle doit aussi être universel et signé, et on ne sait pas si le MIDIServer accepte une signature ad hoc.

## 7. Implémentation

### 7.1 Fichiers à ajouter

```
third_party/MIDISpy/LICENSE            (copie du LICENSE de MIDIApps)
third_party/MIDISpy/MIDISpyClient.c    (tag MIDIMonitor_1_5_4, non modifié)
third_party/MIDISpy/MIDISpyClient.h
third_party/MIDISpy/MIDISpyShared.h
Source/MidiSpySource.h                 (interface C++ indépendante de CoreMIDI)
Source/MidiSpySource.mm                (implémentation macOS ; stub sinon)
Source/MidiStreamParser.h/.cpp         (octets bruts → juce::MidiMessage, testable sans CoreMIDI)
```

### 7.2 `MidiSpySource` (interface proposée)

```cpp
class MidiSpySource {
public:
    struct Listener {
        virtual ~Listener() = default;
        // appelé sur le thread d'écoute MIDISpy
        virtual void spiedMessage(const juce::String& destinationName, const juce::MidiMessage&) = 0;
    };
    static bool isSupported();                       // JUCE_MAC
    static juce::Array<juce::MidiDeviceInfo> availableDestinations();  // = MidiOutput::getAvailableDevices()
    // retourne un message d'erreur vide si OK
    juce::String start(Listener&);                   // crée client + port
    bool connect(const juce::MidiDeviceInfo& dest);  // MIDISpyPortConnectDestination
    void disconnect(const juce::MidiDeviceInfo& dest);
    void stop();
};
```

Détails pour `MidiSpySource.mm` :
- **Correspondance JUCE → CoreMIDI.** Sur macOS, `MidiDeviceInfo::identifier` est l'unique ID CoreMIDI de l'endpoint (`kMIDIPropertyUniqueID`) sous forme de chaîne. **À vérifier** dans `JUCE/modules/juce_audio_devices/native/juce_Midi_mac.mm`. Ensuite, `MIDIObjectFindByUniqueID(identifier.getIntValue(), &obj, &type)` doit renvoyer `type == kMIDIObjectType_Destination`.
- **Sélection par nom.** Réutiliser `ApplicationState::matchDeviceIndex()` et `displayNames()` sur `MidiOutput::getAvailableDevices()`, pour que les noms correspondent à ceux de `sendmidi list`.
- **refCon.** Passer à `MIDISpyPortConnectDestination` un pointeur stable vers une petite struct `{ MIDIEndpointRef, juce::String name, MidiStreamParser parser }` stockée dans un `std::vector<std::unique_ptr<...>>`. On a **un parser par destination**, sinon le running status et le SysEx se mélangent entre ports.
- Le `readBlock` parcourt le `MIDIPacketList` (`MIDIPacketNext`) et pousse `packet->data` et `packet->length` dans le parser de la destination concernée. Il appelle `listener.spiedMessage(...)` pour chaque message complet.
- En dehors de macOS, `isSupported()` renvoie false et les autres méthodes ne font rien.

### 7.3 `MidiStreamParser`

C'est un parseur MIDI 1.0 en flux. Il est nécessaire parce qu'un paquet peut contenir plusieurs messages, utiliser le running status ou ne contenir qu'un fragment de SysEx.
- Garder le dernier status de canal (running status). Les messages System Common réinitialisent le running status.
- Émettre immédiatement les Real-Time (`F8`–`FF`), même au milieu d'un SysEx, sans casser le SysEx en cours.
- Accumuler le SysEx de `F0` à `F7` d'un paquet à l'autre, puis émettre `juce::MidiMessage::createSysExMessage(...)` (ou le constructeur brut, selon ce que ReceiveMIDI attend pour `syx`/`syf` : regarder comment `outputMessage` et `SYSTEM_EXCLUSIVE_FILE` lisent les données).
- Prévoir une taille maximale de SysEx (par ex. 1 Mo). Au-delà, abandonner le message et logguer sur stderr.
- Ignorer les data bytes orphelins (sans status).

Le constructeur `juce::MidiMessage(const void*, int, int& numBytesUsed, uint8 lastStatusByte, double, bool)` peut servir pour les messages courts, mais il ne gère pas le SysEx réparti sur plusieurs paquets. D'où le parser dédié.

### 7.4 Intégration dans `ApplicationState`

Fichiers : `Source/ApplicationCommand.h`, `Source/ApplicationState.h`, `Source/ApplicationState.cpp`.

1. **Enum `CommandIndex`** : ajouter `SPY` et `SPY_LIST`.
2. **Déclaration des commandes**, à côté de `dev`, `virt`, `pass` et `list` (~ligne 121 de `ApplicationState.cpp`) :
   ```cpp
   commands_.add({"spy",  "",  SPY,      -1, {"(name)"}, {"Spy on what apps send to this MIDI output port, or all ports (macOS)"}});
   commands_.add({"spyl", "spy-list", SPY_LIST, 0, {""}, {"Lists the MIDI output ports that can be spied on (macOS)"}});
   ```
   Vérifier le comportement d'un `expectedOptions_ == -1` (option facultative) dans `handleVarArgCommand()` : `virt` fonctionne déjà ainsi.
3. **`executeCommand`** : traiter `SPY_LIST` comme `LIST`, mais sur `MidiSpySource::availableDestinations()`, puis `systemRequestedQuit()`. Pour `SPY` : si la plateforme n'est pas supportée, message d'erreur et `EXIT_FAILURE`. Sinon, `spy_.start(*this)` puis connexion à la destination nommée, ou à toutes si aucun nom n'est donné. Mémoriser le nom demandé (`spyName_`, `spyAll_`).
4. **`ApplicationState`** implémente `MidiSpySource::Listener::spiedMessage`, qui appelle le même chemin que `handleIncomingMidiMessage(nullptr, msg)`. En mode « toutes les destinations », préfixer la ligne par `[nom du port]`. Ajouter un champ dans `DisplayState` ou un membre temporaire lu par `outputMessage`, et ne pas modifier la sortie `dump`, qui doit rester 1:1.
5. **Threads** : `handleIncomingMidiMessage` est appelé sur le thread CoreMIDI de JUCE pour `dev`/`virt`, et désormais aussi sur le thread MIDISpy. Il modifie un état partagé (`rpnDetector_`, `lastCC_`, `clockTimes_`, moteur JS, `std::cout`). **Ajouter un `juce::CriticalSection`** pris au début de `handleIncomingMidiMessage`, ou bien interdire de combiner `spy` avec `dev`/`virt`. Le verrou est la solution recommandée, car il permet de voir les deux directions (`dev X spy X`).
6. **Boucle de rétroaction** : si `pass Y` est actif et qu'on espionne `Y` (ou toutes les destinations), chaque message renvoyé vers `Y` est de nouveau espionné, ce qui fait une boucle infinie. **Refuser** cette combinaison avec un message clair. En mode `spy` sans nom combiné à `pass Y`, exclure `Y` des destinations espionnées.
7. **Hot-plug** : dans `timerCallback()`, comme pour `midiIn_`, vérifier toutes les secondes la liste des destinations :
   - en mode nommé, reconnecter quand la destination réapparaît (message sur stderr comme pour `dev`) ;
   - en mode « toutes », connecter les nouvelles destinations ;
   - ignorer `kMIDISpyConnectionAlreadyExists` ;
   - retirer les destinations disparues de la table des refCon **après** `MIDISpyPortDisconnectDestination`.
8. **`shutdown()`** : appeler `spy_.stop()` (port puis client dispose) avant de fermer `sysexOutput_`.
9. **Timestamps** : l'option `ts` de ReceiveMIDI utilise l'heure murale à l'affichage (`outputTimestamp()`), donc rien à changer. Ne pas utiliser `packet->timeStamp` pour l'affichage : pour des paquets espionnés, c'est l'heure *demandée* par l'émetteur (parfois dans le futur, ou 0).
10. **Aide** : mettre à jour `printUsage()`, qui reprend automatiquement `commands_`, ainsi que le README (section commandes + section « Spy mode (macOS) » expliquant le prérequis du driver).

### 7.5 Build

- Projet Projucer : `receivemidi.jucer`. Ajouter les nouveaux fichiers dans le groupe Source avec `compile="1"` pour les `.mm` et `.c`, et `third_party/MIDISpy` dans les « Header search paths » de l'exporter `XCODE_MAC`. Regénérer `Builds/MacOSX` avec Projucer.
- Le `.jucer` cherche JUCE dans `../../JUCE/modules`, relatif à `Builds/MacOSX`, donc `JUCE/` à la racine du repo. Ce dossier n'est pas un submodule : le cloner (`git clone https://github.com/juce-framework/JUCE.git`), à la version utilisée par la CI du projet si elle est fixée.
- Frameworks : CoreMIDI est déjà lié par `juce_audio_devices`. Ajouter **CoreServices** (inclus par `MIDISpyClient.c`) et vérifier CoreFoundation dans les frameworks de l'exporter Mac.
- `MIDISpyClient.c` utilise les blocks Apple : clang les active par défaut sur Darwin. Rien à faire, sauf si le projet passe `-fno-blocks`.
- `.mm` en Objective-C++. Ne pas inclure `MIDISpyClient.h` dans un header vu par le code multiplateforme (`ApplicationState.h`).
- L'exporter Mac a `hardenedRuntime="1"`. Le client ne fait que des lookups `CFMessagePort` (Mach) vers le MIDIServer, ce qui devrait passer sans entitlement. **À vérifier** sur un build signé avec `Scripts/build-macos.sh`.
- Les exporters Linux et Windows ne doivent pas compiler `MidiSpySource.mm` ni `MIDISpyClient.c`. Utiliser un stub `MidiSpySource_stub.cpp` exclu de l'exporter Mac, ou garder l'implémentation sous `#if JUCE_MAC` dans un `.cpp` et le code Objective-C dans un `.mm` Mac-only.
- Le projet de tests `Tests/ReceiveMIDITests.jucer` doit compiler `MidiStreamParser.cpp`.

## 8. Tests et critères d'acceptation

**Unitaires** (`Tests/`, sans CoreMIDI) sur `MidiStreamParser` :
- un paquet contenant 3 Note On, dont 2 en running status ;
- un SysEx réparti sur 3 paquets, avec un `F8` (clock) inséré au milieu ;
- des data bytes orphelins ignorés ;
- un SysEx trop long abandonné.

Réutiliser le test seam existant `ApplicationState::configure()` / `receive()` pour vérifier qu'un message produit par le parser s'affiche comme un message reçu par `dev`.

**Manuels** sur macOS (avec SendMIDI installé et le driver de MIDI Monitor présent) :
1. `receivemidi spyl` liste les mêmes ports que `sendmidi list`.
2. `receivemidi spy "IAC Driver Bus 1"`, puis dans un autre terminal `sendmidi dev "IAC Driver Bus 1" on 60 100` : la ligne Note On s'affiche.
3. Même test avec une page Chrome Web MIDI qui envoie vers un appareil USB réel : les messages s'affichent, y compris un SysEx de plus de 1 Ko envoyé en un seul `send()`.
4. `receivemidi spy` sans nom, avec deux sorties actives : les lignes sont préfixées par le bon nom de port.
5. Débrancher puis rebrancher l'appareil USB pendant `spy "<appareil>"` : message de déconnexion, puis reconnexion automatique.
6. Renommer temporairement le driver (le sortir de `MIDI Drivers` et redémarrer le MIDIServer avec `sudo killall MIDIServer`, il se relance tout seul) : `spy` affiche le message d'erreur du §6 et sort avec un code non nul.
7. `receivemidi spy X pass X` est refusé avec un message clair.
8. `dev X spy X ts` affiche les deux directions, sans plantage ni ligne entremêlée (lancer un flux dense, par exemple `sendmidi` en boucle, pendant 1 minute).
9. Sur Linux, `receivemidi spy` affiche « not supported » et sort en `EXIT_FAILURE`. Le build Linux existant et sa CI restent verts.

## 9. Risques et questions ouvertes

- **Pérennité de l'API driver** : les CFPlugin MIDI drivers et `MIDIDriverEnableMonitoring` sont anciens. MIDI Monitor fonctionne encore sur les macOS récents, mais il faut tester sur la version de macOS de l'utilisateur.
- **Compatibilité client/driver** : si l'utilisateur met à jour MIDI Monitor, le protocole `CFMessagePort` pourrait changer. Vendoriser depuis le même tag que le MIDI Monitor installé.
- **Upstream** : si le but est une PR vers ReceiveMIDI, la dépendance à un driver tiers installé par une autre app est probablement un point de discussion avec le mainteneur. Ouvrir une issue avant de faire la PR.
- **MIDI 2.0 / UMP** : MIDISpy livre des `MIDIPacketList` (MIDI 1.0). C'est suffisant ici.

## 10. Références

- ReceiveMIDI : https://github.com/gbevin/ReceiveMIDI (`Source/ApplicationState.cpp` : `commands_.add`, `executeCommand`, `tryToConnectMidiInput`, `timerCallback`, `handleIncomingMidiMessage`, `shutdown`)
- MIDIApps / SnoizeMIDISpy : https://github.com/krevis/MIDIApps (`Frameworks/SnoizeMIDISpy/Framework/MIDISpyClient.{c,h}`, `MIDISpyShared.h`, `MIDISpyDriverInstallation.m`), tag `MIDIMonitor_1_5_4`
- rig-capture : https://github.com/teemow/rig-capture (`third_party/MIDISpy/README.md`, `Sources/CSpy/CSpy.c`, `Sources/CSpy/include/CSpy.h`, `Makefile` cibles `vendor-midispy`/`install-driver`)
- MIDI Monitor : https://www.snoize.com/MIDIMonitor/
