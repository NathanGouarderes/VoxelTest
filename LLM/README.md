# LLM : le modèle de langage des habitants

Ce dossier part **avec le jeu**. Le joueur ne télécharge rien d'autre.
Le programme `llama-server.exe` tourne sur la machine du joueur, sans Internet.
Sans lui, les habitants parlent quand même, avec des phrases simples.

## Changer de modèle

1. Mets un fichier `.gguf` dans `LLM/models`.
2. Dans `LLM/llm.ini`, écris son nom : `Model=le-fichier.gguf`.
3. Relance le jeu. La commande `VoxelAI.Llm` dit s'il est prêt.

Seul un fichier de `LLM/models` est accepté. Un serveur de jeu ne peut jamais choisir ce fichier à ta place.

| Réglage | Sens |
|---|---|
| `Enabled` | `False` (défaut) : phrases simples, aucun coût. `True` : le modèle redit les phrases avec ses mots |
| `Threads` | 0 : choisi par le jeu (2 au processeur, 4 avec la carte graphique) |
| `GpuLayers` | 0 : processeur seul. -1 : la place libre de la carte graphique. 99 : tout sur la carte |
| `GpuKeepMb` | avec -1 : mégaoctets de la carte laissés au jeu |
| `Style` | `auto` : consigne libre si le fichier dépasse 4 Go, sinon sobre. Ou `libre`, `sobre` |
| `Context` | mémoire de travail du modèle, en jetons |

**Pourquoi il est éteint au départ.** Sur un Ryzen 7700X avec une RTX 4070, le jeu perd environ 13 % d'images par seconde pendant
que le modèle écrit (5 à 9 secondes par conversation).

## Un serveur dédié avec sa carte graphique

C'est là qu'un gros modèle a sa place : le serveur écrit pour tout le monde, les joueurs ne perdent rien.
Mets par exemple Gemma 4 12B (7,4 Go, Apache 2.0) dans `LLM/models`, puis :

```ini
Enabled=True
Model=gemma-4-12B-it-Q4_K_M.gguf
GpuLayers=99
```

Mesuré hors du jeu : 2 s par conversation. Sur la **même carte que le jeu**, il fait tomber les images de 34 à 8 par seconde.

## Pour le développeur : refaire ce dossier

`bin/` et `models/` ne sont pas dans git. Il faut les remettre avant de créer le jeu à distribuer.
**Tout ce qui est dans `models/` part avec le jeu** : n'y laisse que le modèle choisi.

| Fichier | Adresse | Taille (octets) | SHA-256 |
|---|---|---|---|
| llama.cpp b13759 (zip, à ouvrir dans `bin/`) | https://github.com/ggml-org/llama.cpp/releases/download/b13759/llama-b13759-bin-win-vulkan-x64.zip | 31213082 | `fd87831806e9cfb0287c46d0d923fd31fc040abbc57b0e3c72177a800963d8b8` |
| Qwen3.5-2B-Q4_K_M.gguf | huggingface.co/unsloth/Qwen3.5-2B-GGUF, révision `f6d5376be1edb4d416d56da11e5397a961aca8ae` | 1280835840 | `aaf42c8b7c3cab2bf3d69c355048d4a0ee9973d48f16c731c0520ee914699223` |

De ce zip, `bin/` garde : `llama-server.exe`, `llama-server-impl.dll`, `llama-common.dll`, `llama.dll`, `mtmd.dll`,
`libomp.dll` et les `ggml*.dll` sauf `ggml-rpc.dll`.

Vérifier un fichier (PowerShell) : `Get-FileHash LLM\models\le-fichier.gguf`

## Licences

`licences/` part avec le jeu : MIT (llama.cpp), Apache 2.0 avec exceptions LLVM (OpenMP), Apache 2.0 (le modèle).
