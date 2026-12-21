# Installer Projucer 9.0.6 sur le Mac

Projucer génère les projets de build de ReceiveMIDI (Xcode, Makefile Linux,
Visual Studio) à partir des fichiers `.jucer`. Sur la branche `feature/spy`, il
sert à régénérer les projets Xcode (étape 2 de `TODO-spy-macos.md`).

## Pourquoi la version 9.0.6 exactement

- Les modules JUCE intégrés au dépôt (`JuceLibraryCode/modules`) sont ceux de
  JUCE 9.0.6, avec quatre patches locaux (`Patches/README.md`).
- Une autre version de Projucer produirait des fichiers différents, et
  copierait des modules d'une autre version au moment de la régénération.

## Où placer JUCE

Le `.jucer` principal cherche les modules dans `../../JUCE/modules`, chemin
**relatif au dossier du fichier `.jucer`**, c'est-à-dire la racine du dépôt.
JUCE doit donc être placé deux niveaux au-dessus du dépôt :

| Dépôt | Dossier JUCE attendu |
|---|---|
| `~/dev/ReceiveMIDI` | `~/JUCE` |
| `~/Projets/audio/ReceiveMIDI` | `~/Projets/JUCE` |

Le projet de tests (`Tests/ReceiveMIDITests.jucer`) utilise les modules du
dépôt et ne dépend pas de cet emplacement.

Dans les commandes ci-dessous, se placer d'abord à la racine du dépôt :

```sh
cd ~/dev/ReceiveMIDI                       # adapter
JUCE_PARENT="$(cd ../.. && pwd)"
echo "JUCE sera installé dans : $JUCE_PARENT/JUCE"
```

Si un dossier `$JUCE_PARENT/JUCE` existe déjà avec une autre version,
le renommer d'abord (par exemple `mv "$JUCE_PARENT/JUCE" "$JUCE_PARENT/JUCE-old"`).

## Méthode 1 : l'archive officielle (recommandée)

L'archive macOS de la release contient un dossier `JUCE/` avec
`Projucer.app`, déjà compilé et signé, et les modules :

```sh
curl -L -o /tmp/juce-9.0.6-osx.zip \
  https://github.com/juce-framework/JUCE/releases/download/9.0.6/juce-9.0.6-osx.zip
unzip -q /tmp/juce-9.0.6-osx.zip -d "$JUCE_PARENT"
rm /tmp/juce-9.0.6-osx.zip
```

On obtient `$JUCE_PARENT/JUCE/Projucer.app` et `$JUCE_PARENT/JUCE/modules/`.

Le téléchargement avec `curl` évite l'attribut de quarantaine que pose un
navigateur. Si macOS refuse quand même d'ouvrir Projucer (« impossible de
vérifier le développeur »), retirer cet attribut :

```sh
xattr -dr com.apple.quarantine "$JUCE_PARENT/JUCE/Projucer.app"
```

## Méthode 2 : compiler Projucer depuis les sources

À utiliser seulement si l'archive pose problème. Il faut Xcode.

```sh
git clone --branch 9.0.6 --depth 1 https://github.com/juce-framework/JUCE.git "$JUCE_PARENT/JUCE"
xcodebuild -project "$JUCE_PARENT/JUCE/extras/Projucer/Builds/MacOSX/Projucer.xcodeproj" \
  -target "Projucer - App" -configuration Release SYMROOT=build build
```

Projucer est alors dans
`$JUCE_PARENT/JUCE/extras/Projucer/Builds/MacOSX/build/Release/Projucer.app`.
Dans la suite, remplacer `$JUCE_PARENT/JUCE/Projucer.app` par ce chemin.

## Vérifier l'installation

```sh
P="$JUCE_PARENT/JUCE/Projucer.app/Contents/MacOS/Projucer"
"$P" --help | head -5                                       # la ligne de commande répond
grep -m1 "version:" "$JUCE_PARENT/JUCE/modules/juce_core/juce_core.h"   # doit indiquer 9.0.6
ls ../../JUCE/modules/juce_audio_devices >/dev/null && echo "modules trouvés"   # depuis la racine du dépôt
```

Pour la suite, définir la variable `P` dans le terminal, ou ajouter un alias
à `~/.zshrc` :

```sh
alias projucer="$JUCE_PARENT/JUCE/Projucer.app/Contents/MacOS/Projucer"
```

Contrôle facultatif dans l'interface : ouvrir `receivemidi.jucer` dans
Projucer. Dans la section *Modules*, aucun module ne doit être en rouge. Sinon,
renseigner *Projucer > Settings > Global Paths > Path to JUCE* avec
`$JUCE_PARENT/JUCE`. Fermer ensuite **sans enregistrer** : un enregistrement
depuis l'interface régénère les projets, comme `--resave`, et écrase aussi les
patches.

## Utilisation pour ReceiveMIDI

Toujours depuis la racine du dépôt :

```sh
"$P" --resave receivemidi.jucer
"$P" --resave Tests/ReceiveMIDITests.jucer

# --resave recopie les modules de $JUCE_PARENT/JUCE dans le dépôt et efface
# les patches locaux : les restaurer immédiatement
git checkout -- JuceLibraryCode/modules JuceLibraryCode/AppConfig.h

git status --short
git diff --stat
```

Les changements attendus et ceux qui doivent alerter sont détaillés à
l'étape 2 de `TODO-spy-macos.md`.

## Dépannage

- **Des fichiers changent sous `JuceLibraryCode/modules` après le resave** :
  c'est normal tant que le `git checkout` ci-dessus n'est pas fait. S'ils
  restent modifiés ensuite, vérifier qu'on est bien à la racine du dépôt.
- **Le diff touche des centaines de lignes de `project.pbxproj` ou de
  `JuceHeader.h`** : vérifier la version de Projucer (`grep` ci-dessus). Une
  version différente de 9.0.6 réécrit beaucoup plus que les nouveaux fichiers.
  Annuler avec `git checkout -- .`, puis recommencer avec la bonne version.
- **Projucer ne trouve pas les modules** : `../../JUCE/modules` n'existe pas
  depuis la racine du dépôt. Revoir « Où placer JUCE », ou créer un lien
  symbolique : `ln -s /chemin/vers/JUCE "$JUCE_PARENT/JUCE"`.
- **Le dossier JUCE ne doit pas aller dans le dépôt** : il n'est pas dans
  `.gitignore`. S'il est placé par erreur à la racine du dépôt, il apparaîtra
  dans `git status` et risque d'être commité.
