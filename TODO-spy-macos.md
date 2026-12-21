# TODO : terminer la commande `spy` sur macOS

Ce fichier décrit ce qu'il reste à faire sur le Mac pour terminer la commande
`spy` de la branche `feature/spy`. Il complète `HANDOFF-receivemidi-spy.md`,
l'analyse de départ.

## Ce qui est déjà fait (sous Linux)

| Élément | Fichiers | État |
|---|---|---|
| Client MIDISpy copié depuis le tag `MIDIMonitor_1_5_4` (commit `0982b7e`), non modifié | `ThirdParty/MIDISpy/` | fait |
| Commandes `spy (name)` et `spyl` / `spy-list`, aide, README | `Source/ApplicationState.*`, `Source/ApplicationCommand.h`, `README.md` | compilé et testé sous Linux |
| Interface `MidiSpy` ; `MidiSpyStream` (octets espionnés → `MidiMessage` via `MidiDataConcatenator`) ; version vide hors macOS | `Source/MidiSpy.h`, `Source/MidiSpy.cpp` | compilé et testé sous Linux |
| Implémentation macOS (client + port MIDISpy, recherche de l'endpoint CoreMIDI) | `Source/MidiSpy_mac.mm` | **écrite, jamais compilée** |
| Compilation du client C, via un `.m` qui l'inclut | `Source/MidiSpyClient_mac.m` | **jamais compilé** |
| Verrou commun à l'entrée MIDI et au spy, étiquette `[port]`, refus de `pass` sur le port espionné, suivi des ports qui apparaissent ou disparaissent | `Source/ApplicationState.cpp` | compilé et testé sous Linux (sans driver) |
| Tests unitaires (catégorie `Spy`, 40 vérifications ; 163 au total) | `Tests/SpyTests.cpp` | passent sous Linux, en Release et en Debug |
| Fichiers ajoutés aux `.jucer`, aux Makefiles Linux et aux projets Visual Studio | `*.jucer`, `Builds/LinuxMakefile`, `Builds/VisualStudio2022`, `Tests/Builds/...` | édités à la main ; Linux vérifié, Windows non vérifié |
| **Projets Xcode** | `Builds/MacOSX/*.xcodeproj`, `Tests/Builds/MacOSX/*.xcodeproj` | **pas à jour** : à régénérer (étape 2) |

Tant que l'étape 2 n'est pas faite, le build macOS échoue à l'édition des
liens (symboles `MidiSpy` introuvables). Si la branche est poussée avant, le
job macOS de la CI sera rouge.

## 1. Préparer le Mac

- [ ] Récupérer la branche `feature/spy`. Elle n'existe que sur la machine
      Linux : la pousser vers un remote à soi, ou la récupérer en SSH depuis
      le Mac
      (`git fetch ssh://<machine-linux>/pri/dev/ReceiveMIDI feature/spy:feature/spy`).
- [ ] Vérifier que le driver est installé :
      `ls ~/Library/Audio/MIDI\ Drivers/` doit contenir `MIDI Monitor.plugin`.
      Sinon, lancer MIDI Monitor une fois.
- [ ] Vérifier la version de MIDI Monitor (menu *MIDI Monitor > About*).
      Si ce n'est pas la 1.5.4, recopier les trois fichiers depuis le tag
      correspondant
      (`git ls-remote https://github.com/krevis/MIDIApps.git 'refs/tags/MIDIMonitor_*'`)
      et comparer `MIDISpyShared.h`. C'est le protocole entre le client et le
      driver : il doit correspondre au driver installé. Mettre à jour
      `ThirdParty/MIDISpy/README.md`.
- [ ] Récupérer SendMIDI et le compiler, pour les tests manuels :
      `git clone https://github.com/gbevin/SendMIDI` puis le `xcodebuild` de la CI.
- [ ] Activer le bus IAC : *Configuration audio et MIDI > Fenêtre > Studio MIDI*,
      double-clic sur *Gestionnaire IAC*, cocher *Le gestionnaire est en ligne*,
      avec au moins deux bus.

## 2. Régénérer les projets Xcode avec Projucer 9.0.6

Les `.jucer` connaissent déjà les nouveaux fichiers. Seuls les projets Xcode
ne sont pas à jour, faute de Projucer sous Linux.

- [ ] Installer Projucer et JUCE **9.0.6** à l'emplacement attendu (deux
      niveaux au-dessus du dépôt, jamais dans le dépôt) en suivant
      `INSTALL-PROJUCER-macos.md`.
- [ ] Régénérer :
      ```sh
      P=/Applications/JUCE/Projucer.app/Contents/MacOS/Projucer   # adapter
      "$P" --resave receivemidi.jucer
      "$P" --resave Tests/ReceiveMIDITests.jucer
      ```
- [ ] **Tout de suite après**, restaurer les patches JUCE, que `--resave`
      écrase (voir `Patches/README.md`) :
      ```sh
      git checkout -- JuceLibraryCode/modules JuceLibraryCode/AppConfig.h
      ```
- [ ] Relire `git status` et `git diff --stat`. Changements attendus :
  - les deux `project.pbxproj` gagnent `MidiSpy.cpp`, `MidiSpy.h`,
    `MidiSpy_mac.mm` et `MidiSpyClient_mac.m`, plus `SpyTests.cpp` pour les
    tests ;
  - les Makefiles Linux et les projets Visual Studio ne devraient pas changer
    ou presque, puisque mes modifications reproduisent ce que génère Projucer
    (même calcul des noms d'objets). Un écart de mise en forme se garde (c'est
    la version Projucer qui fait foi) ; un écart sur la liste des fichiers est
    à examiner ;
  - le binaire reste `receivemidispy` (`PRODUCT_NAME` dans le `project.pbxproj`
    principal, déjà modifié à la main ; c'est le `targetName` du `.jucer` qui
    le fixe). Le schéma partagé `xcshareddata/xcschemes/receivemidi -
    ConsoleApp.xcscheme` peut disparaître, car Projucer supprime ce dossier :
    ce n'est pas grave, la CI et les commandes ci-dessous utilisent `-target` ;
  - rien d'autre. Toute modification sous `JuceLibraryCode/modules`, de version
    ou de `JUCE_APP_VERSION` signale un problème.
- [ ] Commiter les projets régénérés, à part.

## 3. Compiler et lancer les tests unitaires

- [ ] Compiler, avec les commandes de `.github/workflows/ci.yml` :
      ```sh
      xcodebuild -project Builds/MacOSX/receivemidi.xcodeproj \
        -target "receivemidi - ConsoleApp" -configuration Release SYMROOT=build build
      xcodebuild -project Tests/Builds/MacOSX/ReceiveMIDITests.xcodeproj \
        -target "ReceiveMIDITests - ConsoleApp" -configuration Release SYMROOT=build build
      ```
- [ ] Corriger les erreurs de `Source/MidiSpy_mac.mm` et
      `Source/MidiSpyClient_mac.m`, jamais compilés. Points à surveiller :
  - les macros `check()`/`verify()` d'`AssertMacros.h` (désactivées par
    `__ASSERT_MACROS_DEFINE_VERSIONS_WITHOUT_UNDERSCORES 0` dans le `.mm`) ;
  - le type du bloc passé à `MIDISpyPortCreate` (`MIDIReadBlock`) et
    `Block_copy`/`Block_release` (le projet n'utilise pas ARC) ;
  - la capture d'un `std::shared_ptr` dans le bloc ;
  - `paramErr`/`memFullErr`, qui viennent de `<CoreServices/CoreServices.h>`,
    inclus par le `.c`. En cas d'erreur à l'édition des liens, ajouter
    `extraFrameworks="CoreServices"` à l'exporter `XCODE_MAC` des deux
    `.jucer`, puis régénérer (étape 2).
- [ ] Lancer `./Tests/Builds/MacOSX/build/Release/ReceiveMIDITests` : tout doit
      passer. Sur Mac, le test `Spy` vérifie que `MidiSpy::isSupported()`
      renvoie `true`.
- [ ] `./Builds/MacOSX/build/Release/receivemidispy --help` affiche `spy` et `spyl`.

## 4. Tests manuels

Ces tests valident ce qui ne peut pas l'être sous Linux. Dans les commandes,
`R=./Builds/MacOSX/build/Release/receivemidispy` et `S=<chemin de sendmidi>`.

- [ ] **Liste** : `$R spyl` affiche les mêmes ports que `$S list`.
- [ ] **Cas de base** : `$R spy "IAC Driver Bus 1"`, puis dans un autre terminal
      `$S dev "IAC Driver Bus 1" on 60 100`. La ligne
      `channel 1 note-on C3 100` s'affiche.
- [ ] **Plusieurs messages d'un coup** :
      `$S dev "IAC Driver Bus 1" on 60 100 on 62 100 cc 7 80 pc 5`.
      Tout s'affiche, dans l'ordre.
- [ ] **SysEx de plus de 1 Ko** : envoyer un fichier `.syx` de quelques Ko avec
      `$S dev "IAC Driver Bus 1" syf gros.syx`, recevoir avec
      `$R spy "IAC Driver Bus 1" syf recu.syx`, puis `cmp gros.syx recu.syx`.
- [ ] **Tous les ports** : `$R spy`, puis envoyer sur deux bus IAC. Chaque ligne
      porte le bon `[nom du port]`.
- [ ] **Bonne destination** (le point le plus fragile du code macOS) : sur une
      interface USB à **plusieurs ports**, espionner chaque port l'un après
      l'autre et vérifier que c'est bien son trafic qui s'affiche. JUCE donne
      alors un identifiant de la forme `"<id appareil> <id endpoint>"`, que
      `findDestination` dans `MidiSpy_mac.mm` découpe. Tester aussi un appareil
      MIDI 2.0 ou la session réseau CoreMIDI si possible (patch
      `juce_coremidi-multi-group-endpoints-as-midi-1`). En cas d'erreur,
      afficher `MidiOutput::getAvailableDevices()` (nom + identifiant) et les
      `kMIDIPropertyUniqueID` de `MIDIGetDestination(i)` pour comparer.
- [ ] **Destination virtuelle** : `$R virt "Dest E2E"` dans un terminal (il
      crée une destination), `$R spy "Dest E2E"` dans un deuxième,
      `$S dev "Dest E2E" on 60 100` dans un troisième. Noter si le spy voit le
      trafic des destinations virtuelles : cela décide de la faisabilité d'un
      test de bout en bout (étape 5).
- [ ] **Débranchement et rebranchement** : pendant `$R spy "<appareil USB>"`,
      débrancher (message `got disconnected, waiting`), rebrancher (message
      `Spying on MIDI output port`), puis vérifier que **les messages arrivent
      de nouveau**. Le client MIDISpy fait correspondre les unique IDs aux
      endpoints grâce aux notifications CoreMIDI, reçues sur la run loop du
      thread principal. Si rien n'arrive après le rebranchement, c'est
      probablement que ces notifications ne sont pas traitées. En mode
      `spy` sans nom, ajouter un bus IAC pendant l'exécution : le message
      `Spying on ...` doit apparaître, et le trafic aussi.
- [ ] **Driver absent** : sortir `MIDI Monitor.plugin` de
      `~/Library/Audio/MIDI Drivers`, puis `sudo killall MIDIServer` (il se
      relance tout seul). `$R spy` doit afficher le message qui demande de
      lancer MIDI Monitor et sortir avec le code 1 (`echo $?`). Remettre le
      plugin et relancer `MIDIServer`.
- [ ] **Pass-through** : `$R spy "IAC Driver Bus 1" pass "IAC Driver Bus 1"`
      est refusé avec un message clair. `$R spy pass "IAC Driver Bus 2"` ne
      tourne pas en boucle : le bus 2 est exclu du spy, et le trafic espionné
      sur le bus 1 est renvoyé sur le bus 2.
- [ ] **Les deux sens** : `$R dev "<appareil>" spy "<appareil>" ts` affiche ce
      que l'appareil envoie (sans étiquette) et ce qu'on lui envoie
      (`[nom]`). Le soumettre à un flux dense pendant une minute (par exemple
      `while true; do $S dev "<appareil>" on 60 100 off 60 0; done`) : ni
      plantage ni ligne entremêlée.
- [ ] **Sortie pendant le trafic** : arrêter `$R spy ...` par Ctrl-C pendant un
      flux dense, plusieurs fois. Pas de plantage.
- [ ] **Autres options** sur des messages espionnés : `bpm` (avec une horloge
      MIDI venant d'un séquenceur), `js "..."`, `nn`, `hex`, `dump`, `q`.
- [ ] **Build signé** : le projet active le hardened runtime. Signer en ad hoc
      (`codesign -s - -f --options runtime <binaire>`) puis relancer le cas de
      base, pour vérifier que l'accès au `CFMessagePort` du driver ne demande
      pas d'entitlement. `Scripts/build-macos.sh` signe avec l'identité Uwyn :
      il n'est pas utilisable tel quel.

## 5. Facultatif : test de bout en bout

Seulement si le spy voit les destinations virtuelles (étape 4) : ajouter à
`Scripts/e2e-test.sh` un cas réservé à macOS. `receivemidi virt X` crée la
destination, un second `receivemidi spy X` écoute, et `sendmidi dev X` envoie
les messages entourés des marqueurs CC 119. Le runner macOS de la CI n'a pas
le driver de MIDI Monitor : soit on y installe le plugin avant le test (puis
`killall MIDIServer`), soit on n'active ce cas qu'avec une variable
d'environnement, pour un lancement local.

## 6. Risques connus, à évaluer pendant les tests

- **Accès concurrents dans le client MIDISpy** : `MIDISpyPortConnectDestination`
  et `MIDISpyPortDisconnectDestination` modifient des collections CF, et la
  table unique ID → endpoint est reconstruite à chaque notification CoreMIDI.
  Le thread d'écoute du client les lit en parallèle. MIDI Monitor a le même
  fonctionnement. Le cas ne se présente qu'à l'apparition ou la disparition
  d'un port. Si des plantages apparaissent à ces moments-là, faire les
  connexions sur le thread d'écoute : `MidiSpyClient_mac.m` voit la structure
  du client puisqu'il inclut le `.c`, et peut y exposer un
  `CFRunLoopPerformBlock` sur `listenerThreadRunLoop`.
- **Fermeture** : `MIDISpyClientDispose` arrête la run loop d'écoute sans
  attendre son thread. Un paquet en cours de traitement est ignoré proprement
  (vérification sous verrou dans le bloc), mais le bloc peut être libéré
  pendant qu'il s'exécute. Le risque reste faible, puisque le programme se
  termine.
- **Horodatage** : `ts` et `bpm` utilisent l'heure à laquelle le message est
  espionné, pas le `timeStamp` du paquet (l'heure prévue par l'émetteur,
  parfois dans le futur ou à 0).

## 7. Avant de partager

- [ ] Pousser la branche une fois l'étape 2 faite, et vérifier que la CI est
      verte sur les trois plateformes. Sur le runner macOS, les tests `Spy` ne
      demandent pas le driver.
- [ ] Pour une PR vers gbevin/ReceiveMIDI : ouvrir d'abord une issue (la
      dépendance à un driver installé par une autre application est un choix
      à discuter), et retirer le commit de notes de développement (`CLAUDE.md`,
      `AGENT_LOG.md`, `HANDOFF-receivemidi-spy.md`, ce fichier), ainsi que le
      commit qui renomme le binaire en `receivemidispy`.
- [ ] Pour distribuer `receivemidispy` en paquet signé : `Scripts/build-macos.sh`
      et `Scripts/build-windows.ps1` signent avec les identités de Uwyn, et le
      `.pkg` garde l'identifiant `com.uwyn.receivemidi`, le même que le paquet
      officiel. Il faut y mettre sa propre identité de signature et un
      identifiant de paquet à soi, sinon le reçu d'installation remplacerait
      celui de la version officielle.
