# Project : ST4Ever : The Revival Engine for the Timeless ATARI ST

## 0. Historique des versions de CLAUDE.md
- 2026-05-28: Démarrage du Projet ST4Ever : l'ensemble des éléments du projet sont gérés sous Github - [ST4EVER](https://github.com/onclemarcel/ST4Ever)
- 2026-06-20: UC30G développé, la première phase de construction des briques de bases de ST4Ever est atteinte. Il faut consolider les bases, évaluer l'architecture globale, vérifier que les tests sont suffisants et couvrants => développement de scripts dans ./tools pour récupérer les informations présentes dans les fichiers sources.
- 2026-07-26: Renumérotation UC31–UC39/UC32A-C → UC101–UC109/UC102A-C (voir §7) pour laisser UC30nn disponible aux futures évolutions de `annotate.c` ; l'ancien UC30H (dette technique R25) devient UC31, étendu à l'Étape 2 de la migration API fichiers. Étape 1 réalisée : `src/file_backend.h` + `win/win_file.c` (pattern gui.c/renderer.c) ; `dir.c` délègue désormais à `file_list_dir()` au lieu de dupliquer `FindFirstFileA`.
- 2026-08-22: Test Strategy Change 42 (non consigné ici à l'époque) : squelette `src/widgets.c/.h` (root + label, aucun rendu) branché dans `gui_open_window()`, tags `[WID]1-8` + tests `INT-WID-001..003` dans `use_case_03.c`, retouches de tags UC11-14/24A.
- 2026-11-11: Reprise après 3 mois d'arrêt — revue du commit 42, création d'UC34 (moteur de widgets), statut UC30F corrigé (Phase 1 seulement), pièges de tagging consolidés en R25.1, plan de reprise en §7 ("Session 2026-11-11").
- 2026-11-11: Campagne `use_case_15A.c` → `use_case_15.c` (comparateur strict, 5 instructions 68000 ajoutées au désassembleur `[DISASM]185-189`) ; revue des écarts `as.c` remontés par Whatisit → UC35 validé, A1/A2 dans la migration 30A/30B, cibles PC sous 0 affichées en 32 bits signé (`[DISASM]190`) (§7 « Session 2026-11-11 (suite 2) »).
- 2026-11-14: Retours Whatisit (débogage sans arrêt, rejeu, échelle N0-N5) analysés → UC36-UC39 proposés, à arbitrer (§7 « Session 2026-11-14 »).

*L'historique des versions antérieures peut être récupéré via le change log github*

## 1. Contexte du projet (mis à jour par Tonton)

***Contexte***: Ce projet est une application console interactive multi-plateforme développée en C pur à but éducatif permettant de:
- lire/écrire des fichiers ATARI ST (texte ou binaires .PRG, .TTP, .TOS)
- créer/lire/extraire des images disques ATARI ST de type .st/.msa à partir de/vers des répertoires PC
- visualiser, modifier, compiler, assembler, désassembler, décompiler les programmes ATARI ST et/ou les disques démos
- émuler les binaires ATARI ST via divers vues (CPU, Mémoire, écran) en pas à pas, temps ralenti ou temps réel 

***User Interaction***: La console interactive permet l'interaction utilisateur via des commandes et des vues GUI associées comprenant:
- un éditeur de fichier texte et/ou fichier source d'un binaire (e.g. assembleur d'un .PRG)
- un éditeur héxadécimal pour l'édition des binaires (e.g. un .PRG, .TTP)
- une vue assembleur 68000 au format DevPac3 ATARI ST pour les sections binaires pertinentes de la vue hexadécimale (e.g. .text ou toute plage d'adresse fournie par utilisateur)
- un visualisateur d'arborescence fichiers/répertoires pour les sélections/gestions de fichiers et des images disques .st, .msa, .stx
- une console de trace/logs/erreurs pour l'application et debuggage développeur de ST4Ever
- un moniteur d'exécution des binaires ATARI ST permettant la sélection pas à pas, stop, go, temps d'exécution par instruction
    - un visualisateur CPU 68000 avec état des registres pour l'exécution des binaires
    - un visualisateur mémoire ATARI ST pour l'exécution des binaires
    - un émulateur écran/inputs/outputs ATARI ST simple pour l'exécution des binaires

 ***Objectif éducatif***: ST4Ever est un projet totalement développé from scratch dans un but d'apprentissage du développement en C pur de chaque brique/étape. Cf section R0 pour les principes documentaires du projet afin de maîtriser et maintenir chaque étape de développement.

***Revival***: La phase de "Revival" est une extension de ST4Ever au-delà de l'émulation ATARI ST vers un portage du code d'une démo ST sous forme de C portable exécutable nativement, sans émulateur 68k, sur de multiples cibles. Le comportement de la démo portée ne sera pas strictement exacte par rapport à l'original ST, mais restera fidèle au "feeling" utilisateur : effets visuels reconnaissables, timing VBL raisonnable, son et inputs présents. 

### 1.1 Concepts Opérationnels

***Voir document externe "1 - OC.md"***: le document de Concept Opérationnel contient toutes les informations fonctionnelles visibles utilisateur permettant de cadrer le projet et le découpage du projet en "Use Cases" = Bloc fonctionnel auto-porteur codé / testé / validé entre Claude et Tonton (moi-même) (cf section 6 - Use Cases)

### 1.2 Phases de développement

Le développement s'effectue par Use Cases (voir section 6 - Use Cases), permettant à Claude de progresser phase par phase avec une validation régulière des implémentations fonctionnelles par Tonton. L'objectif reste la lisibilité du code et de l'avancement pour un aspect didactique et éducatif : plus on prend notre temps, mieux on apprend (Voir section 5 - R19 pour le processus de développement)

## 2. Architecture des composants

Le découpage fonctionnel des composants (rôle, API, dépendances, séquences) est dans **SRTD.md §3–§4**.


## 3. Licence & attribution

Le projet est en cours de développement, Pas de redistribution prévue à ce jour
>Si toutefois ST4Ever venait à être redistribué, il le sera sous licence GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007

## 4. Conventions

### 4.1 Langue
Documentation et code en anglais. Ce fichier CLAUDE.md reste en français.

### 4.2 Nommage — notation hongroise

**Préfixes de variables** (minuscule, collés au nom fonctionnel en PascalCase) :

| Préfixe | Type C                          | Exemples                        |
|---------|---------------------------------|---------------------------------|
| `b`     | `st_bool_t`                     | `bRunning`, `bOpen`             |
| `e`     | `enum *_t`                      | `eCmd`, `eLevel`, `eState`      |
| `i`     | `int`                           | `iLine`, `iArgc`                |
| `ui`    | entier non-signé, `size_t`      | `uiLen`, `uiIndex`              |
| `sz`    | `char *` (chaîne C)             | `szCwd`, `szFmt`, `szFunc`      |
| `p`     | pointeur brut (non-struct)      | `pStart`, `pHandle`             |
| `pt`    | pointeur vers `struct *_t`      | `ptCtx`, `ptMutex`              |
| `ppt`   | pointeur vers `struct **_t`     | `pptMutex`, `pptThread`         |
| `pfn`   | pointeur de fonction            | `pfnEntry`                      |
| `a`     | tableau (précède autre préfixe) | `aszArgv`, `aCmds`              |

Pour les variables de type struct allouées sur la pile (non-pointeur) : préfixe `t`
(e.g. `tCtx`, `tCmd`).

**Variables globales** : `g_<module>_<préfixe><Nom>`, toujours `static` dans leur
`.c` (e.g. `g_trace_bOpen`, `g_line_aCmds`).

**Types fixes** : utiliser `st_u8_t` / `st_u16_t` / `st_u32_t` / `st_i32_t` etc.
(définis dans `common.h`) pour toute donnée à largeur fixe (registres 68000, champs
de structure disque/PRG). Utiliser `int` / `size_t` pour les compteurs et tailles
locales génériques.

**Structures** : nom en `snake_case` terminé par `_t`
(e.g. `parsed_cmd_t`, `line_context_t`).

**Fonctions** : verbe(s) + substantif(s) en `snake_case`
(e.g. `line_init()`, `trace_is_open()`).

**Constantes / macros** : `SCREAMING_SNAKE_CASE` avec préfixe `ST_`
(e.g. `ST_MAX_PATH`, `ST_NO_ERROR`).

### 4.3 Style de code
- Largeur de ligne : 80 colonnes.
- Style d'accolades Allman : `{` sur sa propre ligne pour toutes les structures de
  contrôle et définitions de fonctions.
- Déclarations de variables toutes en tête de fonction (style C89), avant tout code.
  Résultat : l'empreinte mémoire complète de la fonction est visible d'un coup.
- Paramètres de fonction et déclarations de variables alignés verticalement par groupe.
- Pas d'appels de fonctions dans les arguments d'autres appels.
- Préférer des fonctions courtes et bien nommées à du code condensé.

### 4.4 Modèle d'erreur et retours de fonctions

**Code de retour** : toute fonction portable retourne `st_error_t`
(`ST_NO_ERROR` / `ST_ERROR`). Les valeurs fonctionnelles passent par des paramètres
pointeurs `[out]`.

**Visibilité** : toute fonction non déclarée dans un `.h` est `static`.

**`const` sur les paramètres** : `const T *` pour tout paramètre `[in]` pointeur
non modifié.

**Vérification de tous les retours** : chaque appel de fonction — interne, glibc ou
plateforme — a son code de retour testé selon le contrat documenté de la fonction
appelée (référence : MSDN pour Win32, man pages pour POSIX/glibc). Ne pas supposer
qu'une valeur non-nulle signifie succès ; vérifier la valeur exacte attendue
(ex. `WAIT_OBJECT_0`, pas juste `!= 0`).

**Format `LOG_ERROR` selon la couche** :
- Appels Win32 :
  `LOG_ERROR("CreateThread failed: %lu", GetLastError())`
  Si la fonction retourne aussi un code : inclure les deux —
  `LOG_ERROR("WaitForSingleObject failed: result=%lu err=%lu", dwResult, GetLastError())`
- Appels POSIX/glibc :
  `LOG_ERROR("function_name failed: %s", strerror(errno))`
- Allocations mémoire :
  `LOG_ERROR("malloc failed for TypeName")`

**Erreurs non fatales** : si un appel échoue sans bloquer l'application (ex. `fopen`
du fichier log, `localtime`), utiliser `fprintf(stderr, ...)` ou `LOG_INFO` avec
description de la dégradation, puis continuer avec le comportement dégradé documenté.

**Libération avant `return ST_ERROR`** : si des allocations ont réussi avant l'échec,
les libérer dans l'ordre inverse d'allocation et remettre les pointeurs à `NULL`
avant de retourner `ST_ERROR`.

### 4.5 Structure interne des fonctions

Ordre canonique du corps d'une fonction :

```
1. Déclarations de variables locales (toutes en tête)
2. Garde de validation des paramètres  →  LOG_ERROR + return ST_ERROR
3. LOG_TRACE d'entrée (LOG_TRACE est désactivé par défaut)
4. Corps fonctionnel
5. LOG_INFO de sortie (si l'effet est significatif)
6. return
```

**Garde de validation** — toujours en premier après les déclarations :
```c
if (ptParam == NULL)
{
    LOG_ERROR("NULL parameter: ptParam=%p", (void *)ptParam);
    return ST_ERROR;
}
```

**LOG_TRACE** — après la garde. Pas dans les micro-helpers internes (< 5 lignes, aucun effet de bord). Cast `(void *)` obligatoire sur tout pointeur passé avec `%p` :
`LOG_TRACE("ptX=%p uiY=%u", (void *)ptX, uiY)`

**LOG_INFO** — juste avant le `return ST_NO_ERROR` final si la fonction produit
un effet observable. Décrire l'effet : `LOG_INFO("quit requested")` et non
`LOG_INFO("line_cmd_quit OK")`.

**Initialisation des structs `[out]`** :
`memset(ptOut, 0, sizeof(*ptOut))` avant toute affectation de champ.

### 4.6 Documentation des `.h`

Chaque fonction publique est documentée dans son `.h` avec :
```c
/*
 * function_name() - Une ligne de description.
 *
 * Parameters:
 *   param1 [in]     : ...
 *   param2 [out]    : ...
 *   param3 [in/out] : ...
 *
 * Returns:
 *   ST_NO_ERROR  ...
 *   ST_ERROR     ...
 */
```

### 4.7 Macros de log (`trace.h`)

| Macro              | Usage                                                                 |
|--------------------|-----------------------------------------------------------------------|
| `LOG_TRACE(fmt,…)` | Entrée de fonction + paramètres clés. Compactée si consécutive.      |
| `LOG_INFO(fmt,…)`  | État fonctionnel significatif (progression, résultat notable).        |
| `LOG_ERROR(fmt,…)` | Erreur interne : NULL, appel système échoué, état incohérent.        |
| `LOG_TODO(fmt,…)`  | Stub ou code à compléter (marque les UC futurs).                     |


## 5. Décisions Techniques & Recommandations Claude AI / Onclemarcel

**R1 — GUI : utilisation de DirectX2D + X11 à but éducatif**
Bien que des librairies telles que SDL2 soient disponible sous MSYS2 (`mingw-w64-x86_64-SDL2`), et fonctionnent sous Linux sans modification, le développement d'un renderer abstrait adapté au juste besoin de la logique de ST4Ever et d'un backend D2D Windows et X11 Linux permet de mieux comprendre les détails de ce type de code portable, au dépend d'une architecture de l'application plus complexe et d'un temps de développement plus long. 

**R2 — Émulateur 68000 : dispatch par table**
Utiliser une table primaire de 256 entrées `[opcode >> 8]` → groupe d'instructions, puis tables secondaires par groupe de modes d'adressage. Chaque handler modifie la structure `cpu68k_t`. Référence : *MC68000 Programmer's Reference Manual* (Motorola, domaine public). Commencer par le sous-ensemble démo : MOVE/MOVEQ/LEA/CLR, ADD/SUB/CMP, BRA/BSR/Bcc/JMP/JSR/RTS, TRAP.

**R3 — Formats disque : priorité .st → .msa, déprioritiser .stx**
`.st` = dump brut secteur (737 280 octets fixes, trivial). `.msa` = `.st` compressé RLE, simple. `.stx` (Pasti) = format de copy-protection avec timing secteur non-standard, CRC tricks, weak bits — extrêmement complexe. La quasi-totalité des démos fonctionne en `.st` ou `.msa`. Réserver `.stx` à une UC future optionnelle.

**R4 — Modèle de threading : message queues par vue**
Chaque vue GUI tourne dans son thread avec une file circulaire bornée (thread-safe via mutex). Le thread console poste des messages aux vues, les vues renvoient des événements (fichier sélectionné, breakpoint atteint...). La file `gui_msg_queue_t` est définie dans `gui.h` (étroitement liée au sous-système GUI). Les primitives mutex/thread (`st_mutex_t`, `st_thread_t`) sont elles dans `common.h`.

**R5 — Line editor riche : UC dédiée**
Sous MSYS2 (mintty), utiliser `ReadConsoleInput()` avec `ENABLE_PROCESSED_INPUT` désactivé pour capturer les séquences escape VT100 (flèches = `\033[A/B`, Home/End = `\033[H/F`). Historique = tableau circulaire de `ST_MAX_HISTORY` entrées. Tab-completion = `FindFirstFile()` / `opendir()` sur le préfixe courant. Scope UC4.

**R6 — Format PRG : bien documenté, direct**
Header 28 octets (magic `0x601A`, tailles .text/.data/.bss, flags). Fixups = bitstream : `0x00`=fin, `0x01`=sauter 254 octets, sinon offset depuis dernier fixup. Implémentable en ~200 lignes propres. Référence : *Atari ST Internals* (Abacus Books, trouvable en PDF).

**R7 — DEVPAC3 : documenter les différences 68000 standard**
Directives clés : `DC.B/W/L`, `DS.B/W/L`, `EVEN`, `SECTION TEXT/DATA/BSS`, labels locaux `.loop`. VASM (compilateur open-source) implémente la syntaxe Motorola compatible DEVPAC3 — bon code de référence pour l'assembleur et le désassembleur.

**R8 — Assets de test dans use_cases/UC*/**
Inclure dès UC1 : un binaire 68000 minimal hand-crafté (`MOVEQ #42,D0 + RTS` = 4 octets de .text), un header PRG valide autour, une image `.st` de 737 280 octets avec FAT12 valide, et un `.S` DEVPAC3 minimal. Ces fichiers servent de fixtures stables pour tous les UCs suivants.

**R9 — TOS minimal pour les démos**
La majorité des démos contourne le TOS et écrit directement dans les registres matériel. Implémenter en priorité : Line-A (`0xA000-0xA0FF` : affichage, fontes), les registres vidéo Shifter (`0xFF8200-0xFF827F` : palette, résolution, adresse écran), YM2149 (`0xFF8800-0xFF8803` : son). GEMDOS peut rester en stub pour les premières démos.

**R10 — Ordre de développement recommandé**
Phase 1 (UC1–UC9)  : Infrastructure console + Win32 GUI + éditeurs texte/hex.
Phase 2 (UC10–UC14): Désassembleur 68000 (UC10–13) + vue intégrée hex+ASCII+désasm (UC14).
Phase 3 (UC15–UC20): Formats fichiers/disque : PRG fixups, .st/.msa, mount/image.
Phase 4 (UC21–UC30, UC31): CPU 68000 + émulation ST complète + assembleur DEVPAC3
                           + nettoyage technique (dette R25 + migration API fichiers, §7).
Phase 5 (UC101)     : Démo cible via émulateur ST4Ever — référence visuelle + pivot vers revival.
Phase 6 (UC102–UC109): Extension Revival (§8) — analyse, HAL, Pi Zero bare metal, PC natif.

*Note (2026-07-26) : l'ancien UC31 (démo cible) et sa suite (UC32–UC39, UC32A-C)
sont renumérotés UC101–UC109/UC102A-C (voir arbitrage §7 "Renumérotation UC101+ →
anciennement UC31+"), libérant UC31 comme premier numéro disponible après UC30G.
L'ancien UC30H (dette technique R25) devient ce nouvel UC31 ; les prochains
correctifs de même nature, s'il y en a avant UC101, utiliseront UC32, UC33…
(distincts de UC30H/UC30I…, réservés aux futures évolutions de `annotate.c`).*

**R11 — Standard de compilation : `-std=gnu99`**
Les macros `LOG_TRACE`, `LOG_INFO`, `LOG_ERROR`, `LOG_TODO` utilisent la syntaxe `##__VA_ARGS__` (extension GNU) pour permettre un appel sans argument variadique : `LOG_ERROR("message")`. Cette syntaxe est standard pour tous les compilateurs GCC/MinGW-W64. Le Makefile doit utiliser `-std=gnu99` et non `-std=c99`. Les flags `-DST_PLATFORM_WINDOWS` / `-DST_PLATFORM_LINUX` ne doivent **pas** être passés depuis le Makefile : `common.h` les détecte automatiquement via `_WIN32` et `__linux__` définis par GCC, évitant une redéfinition.

**R12 — Exécution des tests depuis la racine du projet**
La cible `make tests` doit être exécutée depuis la racine du projet (là où se trouvent `src/`, `use_cases/`, etc.). Les binaires de test `tests/use_case_NN` utilisent des chemins relatifs pour accéder aux fichiers de test (e.g. `"use_cases/UC01/hello.prg"`). Lancer `tests/use_case_01` directement depuis `tests/` échoue au chargement du PRG de test. La cible `make tests` inclut ce rappel dans son en-tête d'exécution.

**R13 — Maintenance de ce fichier CLAUDE.md**

CLAUDE.md est l'interface de projet entre sessions de conversation. Sa mise à jour relève de Claude à chaque UC, **en cours et en fin**. Voir R19 pour les détails de la phase d'implémentation et la phase de documentation.

**R14 — Non-régression des tests use_case_XX : stratégie "intent-stable, assertion-évolutive"**
Chaque `use_case_XX.c` valide l'**intention fonctionnelle** du UC, pas les détails d'implémentation du stub. Quand un UC ultérieur fait évoluer un comportement, on adapte l'assertion, pas l'intention. Règles :

1. **Documenter l'intention séparément de l'assertion** : chaque bloc de test commence par un commentaire INTENT structuré incluant la chaîne de traçabilité complète issue de SRTD.md :
   ```c
   /* INTENT[INT-XXX-NNN → TC-XXX-NNN → REQ-XXX-NNN → UFR-XXX-NNN]:
    * description du comportement attendu de façon immuable */
   ```
   Quand plusieurs TCs ou REQs consécutifs partagent le même INTENT, les noter en plage (`TC-XXX-001..003`) ou en liste (`REQ-XXX-001,004`). Quand une assertion est mise à jour, ajouter `/* ADAPTED: UCN - raison */` sur la ligne précédente.

2. **Politique lors de l'implémentation d'un UCN** : avant de valider UCN, lancer `make tests`. Si un test antérieur échoue :
   - Comportement stub → réel (attendu) : mettre à jour l'assertion + commenter `ADAPTED: UCN`
   - Régression vraie (inattendu) : corriger le bug, pas le test

3. **Macro `TEST_SKIP` pour tests incompatibles headless** : quand un test UC antérieur suppose un stub mais que l'implémentation réelle requiert un display ou une ressource système (ex : `gui_init` ouvre une vraie fenêtre en UC3), protéger via `#ifdef ST_TEST_LEVEL_UCNN` — le Makefile définit `-DST_TEST_LEVEL_UC01` lors de la compilation de `use_case_01`. La variante `TEST_SKIP("raison")` log le skip sans échouer.

4. **Règle absolue** : `make tests` doit passer entièrement (**0 warning, 0 failure**) avant tout commit d'un nouveau UC. Les tests skippés sont acceptables ; les tests en échec ou les warnings de compilation bloquent.

5. **Ne jamais supprimer un test** : si un comportement antérieur est définitivement remplacé, remplacer l'assertion par un `TEST_SKIP` avec l'explication, pour conserver la traçabilité de l'intention originale.

**R15 — Couverture de tests : nominal et robustesse**
Deux axes de couverture, calibrés par couche. Pas de mesure gcov (stubs faussent les métriques, trop lourd pour projet éducatif). Pas de mocks — utiliser des fonctions stub explicites dans `use_cases/` si nécessaire. Validation GUI reste manuelle.

*Critères par couche :*

| Couche | Nominal | Robustesse | Skip headless |
|---|---|---|---|
| `trace`, `line` (C pur) | 100 % fonctions publiques | tous les `ST_ERROR` documentés | — |
| `ST`, `CPU`, `disasm` | 100 % (par instruction 68k) | NULL + bounds + opcode inconnu | — |
| Fichiers / PRG | 100 % | format KO + fichier vide | — |
| Platform `win/lx` | nominal | partiel | si besoin display |
| GUI / renderer | skip | skip | oui (validation manuelle) |
| Threading | nominal | partiel | oui (UC4+) |

*Cas robustesse prioritaires :*
- `NULL` sur chaque paramètre pointeur → `ST_ERROR` sans crash
- Valeurs limites : `0`, taille max, adresse `0xFFFFFF + 1`
- Formats invalides : PRG magic incorrect, image `.st` tronquée, opcode 68000 inconnu
- État incohérent : double `init`, appel sans `init` préalable, double `close`
- Concurrence : accès simultané à `gui_msg_queue_t` (UC4+)

*Flags 68000 (UC11-UC23)* : pour chaque instruction arithmétique, vérifier explicitement les flags SR (N, Z, V, C, X) contre la spec Motorola, pas seulement le résultat du calcul.

*Convention dans les `use_case_XX.c`* : étiqueter chaque `TEST_ASSERT` avec `[N]` (nominal) ou `[R]` (robustesse) dans le libellé. Ajouter en tête de fichier un bloc bilan :
```c
/* TEST MATRIX - UCnn:
 *   [N] Nominal    : X tests  - all public functions in foo.h, bar.h
 *   [R] Robustness : Y tests  - NULL params, bounds, invalid formats
 *   [S] Skipped    : Z tests  - require display (validated manually)
 */
```

**R16 — Tests manuels : macro `TEST_MANUAL` et cible `make manual`** *(planifié UC4, 2026-05-30)*

Certains tests exigent une validation visuelle (fenêtres GUI, rendu écran) ou une interaction utilisateur et ne peuvent pas être automatisés headless. Séparation stricte :

- **`make tests`** = automatique, 0 interaction, CI-friendly. Les tests non-automatisables sont marqués `TEST_SKIP`.
- **`make manual`** = session de validation humaine. Compile les `use_case_NN` avec `-DST_MANUAL_TEST` et les exécute. Les blocs `TEST_MANUAL` affichent une question et attendent `y/n`.

Macro à ajouter dans `use_cases.h` lors de UC4 :
```c
#ifdef ST_MANUAL_TEST
#define TEST_MANUAL(desc, question) \
    do { \
        printf("  [MANUAL] %s\n  > %s (y/n): ", (desc), (question)); \
        fflush(stdout); \
        { char _c = (char)getchar(); while (getchar() != '\n'); \
          if (_c == 'y' || _c == 'Y') printf("  [PASS]  %s\n", (desc)); \
          else { printf("  [FAIL]  %s\n", (desc)); g_uc_fails++; } } \
    } while (0)
#else
#define TEST_MANUAL(desc, question) \
    printf("  [SKIP] %s (run make manual)\n", (desc))
#endif
```

Convention : remplacer les `TEST_SKIP("[S] ...")` existants qui ont une question visuelle claire par `TEST_MANUAL(desc, question)` lors de l'implémentation réelle du module concerné. Le bloc matriciel d'en-tête devient `[S] Z tests - run make manual`.

**R17 — Traçabilité REQ ↔ fonction** *(établie UC3.1 2026-05-30 — révisée 2026-06-07)*

**§4.x SRTD.md supprimé.** La traçabilité fonction↔REQ est désormais portée à deux niveaux :

1. **Dans `2 - SR.md` §2** : chaque table REQ inclut une colonne `Impl.` avec le(s) nom(s) de fonction(s) — format compact, UC22+.

```
| REQ-TRC-001 | trace shall be initializable | ✓ UC1 | trace_init() |
```

2. **Dans les `.h`** : chaque docstring de fonction publique indique ses REQ parents (optionnel, ajouté progressivement).

Règles :
- **Avant d'implémenter** une nouvelle fonction publique : vérifier qu'un REQ existe dans `2 - SR.md §2`. Sinon, créer le REQ avant d'écrire le code.
- **Lors de la Phase 2** d'un UC : remplir la colonne `Impl.` pour chaque nouveau REQ du UC.
- **Fonctions internes** < 5 lignes sans effet de bord (helpers purs) : REQ optionnel, marquer `—`.
- **UC1–UC21** : traçabilité fonction↔REQ dans l'archivé `SRTD.md §4` — pas de migration rétroactive.

Sens de la traçabilité complète : `UFR (2-SR.md §1) → REQ (2-SR.md §2, col. Impl.) → .c → TC (3-TC.md) → INT (use_case_XX.c)`

**R18 — Titre de fenêtre dynamique pour chaque vue GUI** *(établie UC3.1, planifiée UC3.3, 2026-05-30)*

Chaque vue GUI met à jour sa barre de titre en fonction du contexte courant via `SetWindowTextA` (Win32) / `XStoreName` (X11). Format : `ST4Ever - <Type>: <contexte>`.

Exemples :
- `ST4Ever - Dir: C:\demos\atari\`
- `ST4Ever - Edit: ENCHANT.PRG [hex]`
- `ST4Ever - Execute: ENCHANT.PRG — step 42`
- `ST4Ever - Trace`

Règles :
- Le titre est mis à jour dans le handler `GUI_EVT_PAINT` (ou à tout changement de contexte significatif) via l'API publique de la vue concernée.
- La mise en œuvre est à la charge de chaque UC de vue (UC3.3 dir, UC8 edit, UC25 execute…).
- Sur Windows : `SetWindowTextA(ptState->hWnd, szTitle)` depuis `gui_platform_window_set_title()` à ajouter dans `gui_backend.h`.

**R19 — Flow en 2 phases par UC : code/tests puis documentation/traçabilité** *(établie UC3.3, 2026-05-31 — allégée 2026-07-27)*

Chaque UC suit deux phases distinctes avant clôture :

- **Phase 1 — Implémentation** Pendant cette phase, à partir du tableau de la section 6 - Use Cases, Claude: 
  - identifie dans **1 - OC.md** les concepts opérationnels associés au Use Case. 
  - Analyse la complexité d'implémentation en terme de taille de contexte/tokens de la conversation Claude et/ou nombre de lignes de code à générer approximativement, complexité algorithmique à implémenter
  - Propose un découpage en sous-UC pour simplifier l'implémentation
  - Modifie les sources/includes/Makefile associés au Use case, 
  - `make tests` **0 warning, 0 failure**, 
  - `ST_APP_VERSION` à jour
  - mise à jour CLAUDE.md:
    - **Section 0** Historique : Remplace la dernière ligne (UCxx / date) avec les informations synthétiques de l'UC implémenté, date, résumé des blocs fonctionnels associé en une phrase. Tous les fichiers, CLAUDE.md inclus, sont gérés sous Git.
    - **Section 4** : ajouter toute nouvelle pratique d'implémentation devant s'appliquer uniformément aux UCs suivants (nommage, style, modèle d'erreur…).
    - **Section 5** : ajouter toute nouvelle recommandation technique avec numéro séquentiel (R_N_) et date. Ne jamais renuméroter les recommandations existantes.
    - **Section 7**: Propose des améliorations UX/algorithmiques en supplément des concepts opérationnels pour une meilleure expérience utilisateur et "revival" de l'ATARI ST
    - **Section 6 (tableau)** : mettre à jour le statut du UC courant ; réviser le tableau après décision d'arbitrage (amélioration/découpage);valide le UC en cours et modifie les autres UC si nécessaire/décidé pendant le UC en cours
    - **Section 7** : créer si des améliorations fonctionnelles/UX/algorithmique émergeant pendant le UC. Les soumettre à validation pour planification parmi les UCs existants ou en tant que nouveau UC. L'objectif est de proposer des concepts opérationnels supplémentaires pour améliorer l'expérience utilisateur et la pertinence du revival ATARI ST.
  - Met à jour le fichier **6 - UC.md** *(allégé depuis 2026-07-27 — voir note ci-dessous)* : 
    - uniquement un paragraphe **Points d'attention pour les UCs suivants :** — dépendances entre UCs, pièges connus, ce qu'un futur UC doit savoir avant de toucher tel module. Claude met à jour le tableau de CLAUDE.md section 6 en cohérence. Les points d'attention résolus sont marqués explicitement avec la mention **RÉSOLU UCxx**.
  - rend la main à Tonton Marcel pour relecture, passage des tests manuels (`make manual`), validation fonctionnelle.

- **Phase 2 — Documentation Concepts Operationnels / UFR / REQ / TC / INT** *(SR.md/TC.md en pause depuis 2026-07-27 — voir note ci-dessous)* :
  - Mise à jour de **Tonton**:
    - **1 - OC.md**: mise à jour des concepts opérationnels sur la base des points d'attention ajoutés par Claude dans **6 - UC.md**.

  - Mise à jour de **Claude**:
    - Mise à jour traçabilité dans `use_cases_XX.c` (INTENT, ADAPTED, TEST MATRIX) — pour les modules déjà migrés à la stratégie R23-R28, ceci inclut les tags source `[MODULE]N` + Code Coverage header (R23-R25) : c'est cette traçabilité-là, pas SR.md/TC.md, qui sert désormais de référence courante pour évaluer la couverture et le comportement.
    - **2 - SR.md** / **3 - TC.md** : non mis à jour par défaut ; à réactiver ponctuellement sur demande explicite de Tonton Marcel (ex. audit externe, revue partagée nécessitant une vue REQ/TC formelle).
  
  - **Revue §7** : analyser chaque proposition non arbitrée du UC courant — donner l'avis Claude (ACCEPTÉ / REFUSÉ / MODIFIÉ + justification) et planifier dans le tableau §6 ou clore. Déposer toute nouvelle proposition UX/fonctionnelle émergente du UC dans §7 (avec numéro P séquentiel) avant de demander l'arbitrage de Tonton Marcel.

Règle : **un UC n'est clos que lorsque les deux phases sont complètes** (au sens allégé ci-dessus) et §7 ne contient plus de propositions non arbitrées pour ce UC.

**Note (2026-07-27)** : depuis que la campagne de tagging R23-R28 fait vivre la traçabilité comportementale directement dans les tags `[MODULE]N` du code source et les blocs `INTENT[...]`/`Code Coverage` des `use_case_NN.c`, Tonton Marcel constate qu'il ne se réfère plus à `6 - UC.md` (contrats comportementaux, matrice de tests) ni à `2 - SR.md`/`3 - TC.md` pour comprendre le comportement d'un module ou évaluer sa couverture — ces documents sont devenus redondants avec ce que le code + les tests documentent déjà nativement. `6 - UC.md` reste utile pour un seul usage : un journal de points d'attention et de dépendances entre UCs (ce qu'un futur UC doit savoir avant de toucher tel module), pas une redite du comportement déjà tagué dans le code. Cet allègement ne s'applique pas rétroactivement aux modules déjà couverts (UC00-UC06 et les modules déjà migrés dans la campagne R23-R28), ni à CLAUDE.md lui-même (sections 0/6/7 restent à jour à chaque UC, cf ci-dessus).

**R20 — Mise à jour de `ST_VERSION` à chaque UCx.y** *(établie UC3.3, 2026-05-31)*

`ST_VERSION` dans `common.h` est mis à jour à chaque clôture d'UC. Format : `"MAJOR.MINOR.PATCH"` avec :
- `MAJOR` = 0 (pas encore de release publique)
- `MINOR` = numéro UC principal (ex : 3 pour UC3.x, 4 pour UC4)
- `PATCH` = numéro sous-UC (ex : 3 pour UC3.3, 0 pour UC4)

Exemples : `"0.3.3"` après UC3.3, `"0.4.0"` après UC4. La mise à jour version fait partie du checklist de clôture Phase 2 (R19). Claude ne clôt pas un UC sans avoir mis à jour `ST_VERSION`.

**R21 — Stratégie raw-mode Windows : détection runtime pipe/console** *(établie UC4.2, 2026-06-01)*

MINGW64 (le compilateur du projet) ne fournit pas `termios.h`. La stratégie "termios-first" de R5 est remplacée par une détection runtime via `GetFileType(GetStdHandle(STD_INPUT_HANDLE))` dans `win/win_console.c` :

- `FILE_TYPE_PIPE` (mintty/MSYS2) : stdin est un pipe anonyme Windows. Mintty délivre les octets un par un au fil de la frappe sans buffering ligne côté OS — aucune configuration raw-mode n'est requise. Lecture via `ReadFile()` ; timeout ESC via `PeekNamedPipe()` en polling 5 ms / 50 ms max ; décodage VT100 dans `console_decode_csi()`.
- `FILE_TYPE_CHAR` (cmd.exe) : `SetConsoleMode` sans `ENABLE_PROCESSED_INPUT` / `LINE_INPUT` / `ECHO_INPUT` + `ReadConsoleInputA()` (VK codes pré-décodés, pas de parsing VT100).

Sur Linux, `termios` reste la stratégie unique (dans `linux/lx_console.c`). Cette règle s'applique à tout futur code d'entrée console Windows.

**R22 — Politique LOG_TRACE : cantonner aux fonctions UX et cycle de vie** *(établie UC4.4, 2026-06-01)*

`LOG_TRACE` n'est pertinent que pour répondre à *"quelle action utilisateur a déclenché ce chemin ?"*. Il est contre-productif dans les fonctions appelées en boucle par le moteur de rendu ou les primitives de synchronisation.

**Fonctions sans LOG_TRACE (primitives récurrentes) :**

| Couche | Fonctions purgées |
|---|---|
| `win/win_platform.c` | `platform_mutex_lock/unlock/create/destroy` |
| `src/renderer.c` | `renderer_begin/end_draw`, `renderer_fill/draw_rect`, `renderer_draw_line/text/bitmap`, `renderer_get_font_metrics` |
| `win/win_D2D.c` | `renderer_platform_begin/end_draw`, `renderer_platform_fill/draw_rect`, `renderer_platform_draw_line/text`, `renderer_platform_get_font_metrics` |
| `src/gui.c` | `gui_invalidate`, `gui_get_size`, `gui_msg_post`, `gui_msg_get` |
| `win/win_gui.c` | `gui_platform_window_invalidate/get_size/get_native_handle/set_title` |
| `src/ST.c` | `st_read_byte/word/long`, `st_write_byte/word/long` |

**Fonctions conservant LOG_TRACE (cycle de vie + UX) :**
- Cycle de vie modules : `trace_init/open/close/shutdown`, `gui_init/shutdown`, `renderer_create/resize/destroy`
- Cycle de vie fenêtres : `gui_open/close_window`, `gui_request_close`, `gui_platform_window_create/close`, `gui_platform_init/shutdown`
- Dispatch et navigation : tous les `line_cmd_*`, `dir_handle_key/click`, `dir_open/close`, `dir_navigate_up`, `dir_activate_sel`
- Threads : `platform_thread_create/join/destroy`
- Infrastructure partagée : `gui_msg_create/destroy`, `gui_set_title`

**Règle d'application pour les UCs futurs** : avant d'ajouter `LOG_TRACE` dans une nouvelle fonction, vérifier si elle peut être appelée plus d'une fois par action utilisateur (paint loop, mutex, query) — si oui, omettre le LOG_TRACE.

**R23 — Modèle de test `use_case_NN.c` : `UC_INFO`, `UC_TEST` / `UC_CHECK` / `INTENT`** *(établie 2026-07-01)*

`use_case_00.c` est le modèle de référence à appliquer progressivement dans tous les `use_case_NN.c`. Structure canonique :

1. **En-tête TEST MATRIX** en haut du fichier : nombre de tests `[N]`/`[R]`/`[S]` et liste des groupes.

2. **Variables globales obligatoires** au début du `.c` :
   ```c
   int       g_uc_fails = 0;
   st_bool_t gIsObject  = ST_FALSE;
   ```

3. **Initialisation** dans `main()` : `trace_init(ST_TRUE)` puis `ST4Ever_init()` avant tout test. Toutes les fonctions `xxx_init()` retournent `st_u64_t` (valeur pointeur de leur structure globale statique).

4. **Obtenir un contexte de module** via cast :
   ```c
   trace_context_t *ptCtx = (trace_context_t*)trace_init(ST_FALSE);
   ```
   `trace_init(ST_FALSE)` est idempotent quand déjà initialisé — retourne le contexte existant.

5. **Vérification de structure** : `UC_CHECK_OBJ(ptCtx, ST_TRACE_CTX)` vérifie magic + type et positionne `gIsObject`. Protéger tout accès aux champs par `if (gIsObject) { ... }`.

6. **Blocs INTENT** : chaque groupe de tests commence par :
   ```c
   /* INTENT[INT-xxx-NNN → TC-xxx-NNN → REQ-xxx-NNN → UFR-xxx-NNN]:
    * description du comportement attendu */
   ```
   `xxx` = acronyme module (TRC, GUI, STM, CON, CPU, DIS…). Les INT sont continus entre fichiers (use_case_00.c définit INT-TRC-001..003, use_case_01.c commence à INT-TRC-004).

7. **Macros de test** :
   - `UC_TEST("[N] (TC-xxx-NNN) texte", condition)` — test nominal ou robustesse `[R]`
   - `UC_CHECK("(INT-xxx-NNN) [Chk] texte", appel)` — introduit l'objectif de l'intent au travers de checks préliminaires et vérifie retour ≠ `ST_ERROR`
   - `UC_INFO("(INT-xxx-NNN) text")` - indique le contexte et intent quand UC_CHECK n'est pas nécessaire avant un groupe UC_TEST (permet d'identifier le tag INT-xxx-NNN regroupant les TC-xxx-NNN dans le rapport de test)
   - `UC_CHECK_OBJ(ptr, TYPE)` — vérifie magic + type d'une structure ST4Ever

8. **Helpers locaux** préfixés `ucNN_` (ex: `uc01_load_prg_text()`, `uc01_check_log_entry()`). Utilisés pour vérifier des effets de bord non accessibles via les macros (fichier de log, état RAM, etc.).

9. **Fonctions de test** : une fonction `static void ucNN_groupe()` par groupe fonctionnel, appelée depuis `main()`, avec commentaire docstring standard.

10. **Traçabilité** TC↔REQ↔UFR correcte en Phase 2 — les numéros TC sont séquentiels et continus entre fichiers. La traçabilité incomplète est acceptable en Phase 1 et annotée `REQ-xxx-yyy` en attente.

**R24 — Couverture par tags source : approche progressive** *(établie 2026-07-01)*

Les fichiers `.c` contiennent des tags commentaires de la forme `/* -- [MODULE]N. Description -- */` qui balisent les blocs de code à couvrir. Chaque fonction de test dans `use_case_NN.c` documente dans son docstring (section `Code Coverage`) les tags qu'elle est censée couvrir. 

**Template d'un bloc de test couvrant un tag source** : le tag est recopié tel quel juste avant le commentaire INTENT — cela établit un lien visuel direct entre la portion de code source et le test :

```c
/* -- [TRACE]6. Trace Context must be initialized before logging -- */
/* INTENT[INT-TRC-005 → TC-TRC-012 → REQ-TRC-001 → UFR-xxx-yyy]:
 * trace_log() must silently return without writing anything when
 * bInitialised is FALSE */
ptTrcCtx = (trace_context_t *)ptCtx->ptTraceCtx;
...
```

**Accès aux contextes de modules dans `use_case_NN.c` (NN ≥ 01) :**

`main()` appelle `ST4Ever_init()` et stocke le résultat dans la globale `static ST4Ever_context_t *ptCtx`. La vérification objet `UC_CHECK_OBJ(ptCtx, ST_MAIN_CTX)` est faite une seule fois dans `main()`. Chaque contexte de sous-module est accessible directement via le champ correspondant sans nouvelle vérification d'objet :

```c
trace_context_t *ptTrcCtx = (trace_context_t *)ptCtx->ptTraceCtx;
gui_context_t   *ptGUICtx = (gui_context_t   *)ptCtx->ptGUICtx;
/* etc. pour ptSTMachineCtx, ptConsoleCtx, ptSTLoadCtx, ptSTExecCtx */
```

La vérification de chaque contexte de module (`UC_CHECK_OBJ + if (gIsObject)`) est faite dans `use_case_00.c` — ne pas la répéter dans les `use_case_NN.c` suivants.

**Technique boîte blanche pour tester un chemin interne :**
1. Récupérer le contexte du module via `ptCtx->ptXxxCtx`, caster en `xxx_context_t *`.
2. Forcer le champ interne à la valeur cible → appeler la fonction → vérifier l'effet (via helper `ucNN_check_log_entry()` ou assertion directe) → **restaurer impérativement** le champ à sa valeur d'origine.
3. Utiliser des marqueurs textuels uniques et explicites (e.g. `"TRC6_INIT_GUARD"`) dans les `LOG_xxx` de test pour que `uc01_check_log_entry()` ne produise pas de faux positif sur d'autres lignes du log.

**R24.2 — Les helpers internes doivent être tagués eux aussi ; « déjà couvert par l'appelant » ou rationale d'inaccessibilité** *(établie 2026-07-20, appliquée à `dir.c` [DIR]41-77 / `use_case_04.c`)*

R24 §2 autorisait à ne pas tagger « les fonctions internes < 5 lignes sans effet de bord ». En pratique, un helper statique appelé par un bloc déjà taggué peut lui-même contenir un GUARD, une branche ou un comportement caché/inattendu (troncature silencieuse, sentinelle jamais atteinte, ordre de scan implicite…) qui mérite d'être identifié et documenté même s'il n'est pas testé directement. R24.2 remplace la dispense de tagging par une obligation de **catégorisation complète** : chaque bloc fonctionnel d'un `.c` — y compris à l'intérieur des helpers statiques internes — reçoit un tag `[MODULE]N`, puis tombe dans l'une des trois catégories suivantes.

**Catégorie 1 — Couvert par le test de l'appelant.** Le comportement du helper est exercé indirectement chaque fois que l'appelant taggué est testé (pas besoin d'un nouveau test dédié). Dans le `.c` source, faire suivre le tag d'un commentaire `This helper is currently called by: - Xxx() ([MODULE]M) - tested when <condition>` recensant chaque appelant et le test/scénario qui l'exerce (exemples : `[DIR]41`/`dir_node_create`, `[DIR]54`/`dir_reexpand_path`, `[DIR]62`/`dir_navigate_up` dans `dir.c`). Dans le `use_case_NN.c`, recopier le tag inline juste en amont du bloc `INTENT[...]` de ce scénario **et** l'ajouter à la liste `Code Coverage:` de la fonction de test correspondante (règle R24 §3 inchangée) — même si le tag ne fait l'objet d'aucune nouvelle assertion dédiée.

**Catégorie 2 — Test dédié ajouté.** Le comportement est réellement testable mais n'était pas encore exercé (ex : ordre de tri d'un scan à deux passes, contenu exact d'un préfixe ASCII, mise à jour du titre de fenêtre, auto-scroll clavier, PAGE_UP/PAGE_DOWN). Ajouter le test dans l'un des groupes existants du `use_case_NN.c` (pas de nouveau groupe sauf nécessité), avec son propre `TC-xxx-NNN`/`INTENT[...]`. Les nouveaux TC peuvent être numérotés à la suite du dernier TC existant du module (`TC-DIR-093...`) même si leur position physique dans le fichier n'est pas strictement croissante avec ce numéro — R23 n'exige que l'unicité globale des identifiants, pas un ordre physique strict ; ne pas renuméroter en cascade tout le fichier pour préserver un ordre cosmétique quand le risque de régression dépasse le bénéfice.

**Catégorie 3 — Rationale d'inaccessibilité.** Le bloc est un GUARD défensif ou une branche qu'aucun test de ce binaire ne peut atteindre, et ça n'est pas un oubli mais un fait vérifiable par inspection des appelants. Cas typiques déjà rencontrés :
- **Garde toujours vraie côté appelant** : chaque site d'appel du helper garantit déjà la précondition (ex : `[DIR]48` `dir_node_load_children(NULL, ...)` — aucun appelant ne passe jamais `NULL`).
- **Sentinelle morte** : une valeur défensive n'est plus jamais produite par le code actuel (ex : `[DIR]64/67/68`, `iSelectedFlat == -2` — `dir_open()` initialise toujours à `-1`, aucun chemin n'assigne `-2`).
- **Précondition garantie par l'init** : un champ est initialisé à une valeur qui rend la garde inatteignable en pratique (ex : `[DIR]60/66/73/74`, `iCellH <= 0` — toujours initialisé à une valeur positive avant tout appel possible).
- **Frontière OS/fault-injection** : atteindre le bloc exigerait de sortir du dépôt (ex : `[DIR]58`, remonter jusqu'à la racine réelle du disque) ou de simuler un échec d'un backend externe sans hook de fault-injection disponible (ex : `[DIR]65`, échec de `renderer_create()`).

Dans ce cas, **ne pas** recopier le tag dans un `Code Coverage:` header (le check `[3]` de `check_tags.py` échouerait, car aucune copie inline/INTENT n'existerait). Documenter plutôt chaque tag de cette catégorie dans une section dédiée du `use_case_NN.c`, proche de `main()`, intitulée par convention `Untestable tag rationale (R24.2, CLAUDE.md §5 R24)` : lister le tag, sa raison précise (avec preuve — quel appelant garantit quoi), et grouper les tags qui partagent la même rationale plutôt que de répéter le même paragraphe. Le check `[2]` de `check_tags.py --module <MODULE>` reste `MISSING` pour ces tags — c'est attendu et informationnel (n'affecte jamais `--strict`) ; la section rationale est la preuve que le gap a été analysé, pas ignoré.

**Séquence pour un groupe désigné par Tonton Marcel** (extension de R25) :
1. Identifier chaque helper statique interne appelé par le bloc déjà taggué, même les plus courts.
2. Pour chacun, inspecter *tous* ses sites d'appel dans le `.c` pour déterminer si un argument invalide/une branche peut réellement survenir en pratique.
3. Attribuer un tag `[MODULE]N` (numérotation continue à la suite du dernier tag du module) à chaque GUARD/branche/bloc significatif, y compris ceux jugés inatteignables.
4. Classer chaque nouveau tag en Catégorie 1, 2 ou 3 et appliquer le traitement correspondant ci-dessus.
5. `python3 tools/check_tags.py --module <MODULE> --strict` : 0 erreur attendu ; le rapport `[2]` doit lister uniquement les tags de Catégorie 3 comme `MISSING`, jamais un tag de Catégorie 1/2 non câblé par oubli.
6. `make tests` : 0 warning, 0 failure avant de rendre la main.

**R25 — Procédure de tagging incrémental par groupe de tests** *(établie 2026-07-03, appliquée au Groupe 3 CPU de use_case_01.c)*

Quand Tonton Marcel désigne un groupe de tests existant (bloc de lignes dans un `use_case_NN.c`, typiquement un ancien `test_xxx()` pré-R24) à faire migrer vers la stratégie de traçabilité R24/R23, Claude suit cette séquence — reproductible à l'identique dans une nouvelle fenêtre de contexte :

1. **Identifier les fonctions testées** : lire le bloc de lignes désigné, lister les fonctions publiques du/des fichier(s) `.c` réellement exercées (ignorer les fonctions d'autres modules déjà tagués ailleurs, ex. `st_init()`/`st_write_long()` déjà couverts par `[ST]n`).
2. **Tagger le(s) `.c` source(s), uniquement les fonctions identifiées, pas à pas** : appliquer la taxonomie établie en session (voir historique de conversation / mémoire) — GUARD (garde de validation), STEP (étape séquentielle d'une fonction d'orchestration), DISPATCH BRANCH (une branche `if/else if`/`switch` par tag, y compris la branche par défaut), RESULT (action finale avant `return`). Ne tagger que les branches réellement exercées par les tests de CE groupe — pas la totalité d'un `switch` si seules 2 branches sur 15 sont testées (ex. CPU: seules les branches MOVEQ et Misc/RTS du dispatch de `cpu_step()` ont été tagguées, pas les 13 autres). Les fonctions statiques internes appelées depuis un bloc déjà taggué restent non-tagguées pour l'instant (cohérent avec R24 : progressif, un tag à la fois).
3. **Réécrire le groupe de test** : renommer `test_xxx()` → `ucNN_test_xxx()`, ajouter le docstring `Code Coverage:` (liste des tags recopiés), recopier chaque tag inline juste avant le bloc `INTENT[...]` qu'il documente (R24), reformuler les `UC_TEST`/`UC_CHECK` avec le format `(TC-xxx-NNN)` (R23). **Profiter de cette réécriture pour corriger les assertions obsolètes** trouvées en cours de route (R14 : bug réel → corriger le code ; comportement stub→réel → adapter l'assertion). Ne pas se contenter de faire passer les tests : comprendre *pourquoi* un test échouait avant de le modifier (dans le cas CPU, un test « robustesse » appelait par erreur `cpu_step()` avec des arguments valides au lieu de `NULL`, ce qui exécutait une vraie instruction et décalait toute la séquence de pas — les 5 échecs pré-existants de UC1 venaient tous de ce même bloc et ont été résolus par la restructuration).
4. **Valider avec `python3 tools/check_tags.py --strict`** (et `--module <MODULE>` pour un rapport ciblé) : 0 erreur attendu (tags malformés, unicité INT/TC, cohérence header↔inline↔INTENT, correspondance use_case↔source). Compléter avec `make tests` : 0 warning, 0 failure (R14 §4).
5. **Rendre la main à Tonton Marcel** pour relecture des tests et des comportements identifiés — ne pas clore le groupe/UC sans validation explicite.

Cette procédure est **indépendante du module** : elle s'applique identiquement au Groupe 4 (disassembler stub, `disasm_range()`) et aux groupes suivants. Pour reprendre dans une nouvelle fenêtre de contexte : relire ce paragraphe R25, identifier le prochain groupe désigné par Tonton Marcel, et exécuter les 5 étapes.

**Ne pas dupliquer une vérification déjà garantie par l'ordre séquentiel des tests** *(ajouté suite à relecture Groupe 3, 2026-07-03)* : `main()` de chaque `use_case_NN.c` appelle les groupes dans un ordre fixe, bloquant sur `UC_CHECK_OBJ` en cas d'échec (cf `if (gIsObject) { ucNN_test_a(); ucNN_test_b(); ... }`). Un groupe qui s'exécute APRÈS un autre peut donc supposer que : (a) l'init globale (`ST4Ever_init()`) a réussi, et (b) tout champ forcé à une valeur de test par un groupe précédent a été restauré (règle §4/R24 « restaurer impérativement »). En conséquence :
- Ne **pas** ré-appeler `xxx_init()` avec un `UC_CHECK` en tête d'un nouveau groupe juste pour « re-tester » une init déjà couverte par UC0/le groupe précédent — c'est redondant et n'apporte aucune couverture supplémentaire (exemple corrigé : `UC_CHECK("[N] st_init()", st_init(NULL));` retiré du Groupe 3 CPU).
- Si un état précis doit néanmoins être vérifié en tête de groupe (cas rare), récupérer le pointeur de contexte réel (`ptCtx->ptXxxCtx`) et inspecter les champs directement — ne pas se fier à la seule valeur de retour d'un appel d'init répété.
- Un appel d'init reste légitime quand il **restaure un état que CE groupe vient lui-même de casser** (ex. `st_shutdown()` suivi de `st_init(NULL)` pour tester `cpu_init()` machine éteinte, puis remettre la machine ON avant la suite) — ce n'est pas une duplication, c'est le nettoyage prescrit par R24.

**R25.1 — Pièges connus de la campagne de tagging (consolidés 2026-11-11 depuis les sessions 2026-07-24 → 07-30)**

Chacun de ces pièges a été rencontré au moins une fois, la plupart plusieurs. À relire avant toute session de tagging.

*Placement des tags (checks `[3]`/`[11]`/`[12]`/`[13]`/`[14]` de `check_tags.py`)*
- **Tags groupés juste au-dessus de l'`INTENT[...]` de leur propre scénario**, sans aucun `UC_TEST`/`UC_CHECK` entre l'INTENT précédent et eux. Un tag placé après le dernier INTENT d'une fonction n'est jamais attribué (ERROR `[3]`) ; un tag placé après un TC d'un scénario antérieur est mal attribué (`[13]`/`[14]`). Repli sûr : remonter tous les tags d'une fonction avant son premier INTENT.
- **Un INTENT sans tag nouveau** (2e scénario sur le même chemin de code) est signalé "orphelin" par `[12]` : y re-citer le tag concerné juste avant — re-citation légitime, pas une nouvelle revendication de couverture.
- **Un tag dans le `.c` source doit être strictement dans le corps de la fonction** (après `{`, et dans le `case:` si le bloc est un `switch`) — un tag au-dessus de la signature échoue `[11]`.
- **Le docstring `Code Coverage:` n'est pas décoratif** : `check_tags.py` ne construit un `TestFunction` (et ne compte donc les citations inline comme TESTED) que si le commentaire qui précède immédiatement la fonction contient `Code Coverage:`. Sans lui, toutes les citations inline de la fonction sont invisibles.
- **Section `Untestable tag rationale`** : tout `[MODULE]N` entre crochets dans ce bloc est compté RATIONALE — pour citer un tag MISSING dans la prose de ce bloc, l'écrire sans crochets ("DISASM tag 62").

*Texte et identifiants*
- **Texte du tag recopié octet pour octet** depuis la source (espaces normalisés seulement) — toujours copier via `grep -n '\-\- \[MODULE\]' src/xxx.c`, jamais de mémoire. Vaut pour l'en-tête `Code Coverage:` et pour la copie inline ; si la source coupe une ligne, l'espace injecté par la normalisation compte.
- **Correction en masse d'un texte de tag** : cibler la ligne de la citation, jamais un `content.replace()` sur tout le fichier (un texte court erroné est souvent sous-chaîne d'un texte long correct voisin → suffixes doublés).
- **Un `TC-xxx-NNN` = un seul `UC_TEST`/`UC_CHECK`** (check `[1]`). Les trous dans une plage déclarée sont tolérés, les doublons non.
- **Liste de TC non contiguë dans un INTENT** : `TC-DIS-381...384,536,537` est lu comme la *plage* 381..537 (le parseur prend le dernier nombre comme borne dès que le premier séparateur est `...`) → doublons avec tous les TC intermédiaires. Écrire `TC-DIS-381...384, TC-DIS-536,537` (deux références distinctes).
- **Texte d'un tag source ≤ 90 caractères** (check `[10]`, `[MODULE]N. ` compris) : viser court, et mettre le détail dans un commentaire ordinaire sous le tag.
- **Pas de suffixe lettre** (`INT-EDT-016b`) : les regex capturent `\d+` seulement → collision silencieuse avec l'id de base. Toujours prendre l'entier suivant.
- **Numérotation INT/TC** : ancrer sur le max utilisé *dans les fichiers déjà migrés*, pas sur le max du dépôt (les fichiers non migrés ne font pas autorité). Renumérotation scriptée : traiter aussi la borne de fin des plages (`TC-CON-179...188` → le `188` n'a pas de préfixe).

*Pièges C dans les commentaires*
- Une prose contenant `*/` (`INT-CON-*/TC-CON-*`, `B*/J*`) ferme le commentaire prématurément — casse la compilation côté source, et côté test fait disparaître silencieusement un `TestFunction` (tags MISSING inexpliqués). Vérifier avec `grep -n '[^ ]\*/' fichier | grep -v '^\s*\*/$'`.
- Un glob `UC07/*.prg` dans un commentaire déclenche `-Wcomment` : écrire `UC07/ *.prg`.

*Outillage de test (R27/R28)*
- `bActiveSpies` (`gui_context_t` et `struct renderer_s`) n'est lu qu'à `gui_open_window()`/`renderer_create()` : le positionner **avant** d'ouvrir la fenêtre testée.
- Le spy D2D est un **compteur plafonné** (`WIN_D2D_SPY_MAX_ENTRIES` = 512), pas un ring buffer : au-delà, les appels sont comptés mais pas stockés. Une vue chargée (vraie image disque, panneau disasm) perd les derniers éléments dessinés (ex. le bandeau d'`edit_hex`) — réduire la fenêtre (`win_evt_send_resize()`) et/ou masquer les panneaux avant `win_D2D_spy_reset()`.
- Les assertions dépendant de `win_evt_send_ctrl/alt/shift_key()` (`GetKeyState()` vs `keybd_event()`) sont sujettes à un **flake d'environnement connu** (UC04 CTRL+SPACE, UC08) : relancer le binaire seul avant de conclure à une régression.
- **Flake de timing UC02 `TC-TRC-061..064`** (couleur/tag par niveau dans la vue trace) : un seul `platform_sleep_ms(UC02_REPAINT_DELAY_MS)` (30 ms) entre les 4 `LOG_xxx` et la lecture des spies — environ 1 exécution sur 3 échoue (mesuré 2026-11-11, baseline comprise). Comme `make tests` s'arrête au premier échec, relancer, ou lancer les binaires suivants à la main. Correctif à prévoir (attente active sur la présence des 4 spies plutôt qu'un délai fixe).
- Une fonction `static` sans déclaration `.h` se teste par son appelant public (Catégorie 1 R24.2) — ne pas élargir l'API publique pour un test.

*Clôture d'un fichier migré*
- Finir par un `check_tags.py --strict` **global** (pas seulement `--module`) : les citations inter-modules (`[EVT]N`, `[SPY]N`…) ne sont vues que par le run global.
- Ajouter le fichier à `UC_FILES` du `Makefile` **et** à `--strategy-files` par défaut de `check_tags.py`.
- Fichiers historiques absorbés (ex. `use_case_14A/14B.c`) : supprimés (`git rm`) après vérification qu'aucune référence ne subsiste.

**R26 — Mode script « debug pas-à-pas » pour tester le vrai chemin de dispatch console** *(établie 2026-07-08, Test Strategy Change 13, modèle `uc02_test_trace_toggle()` de `use_case_02.c` lignes 73-142)*

Contexte : `line_cmd_trace()` et `line_dispatch()` sont `static` — aucun appel direct depuis un binaire de test. Jusqu'à Test Strategy Change 12, UC2 contournait cela de deux façons : (a) simuler la séquence en appelant directement l'API `trace_*()` publique (fidèle au comportement mais ne teste pas le *parsing/dispatch* réel), ou (b) exécuter un script complet via `line_run()` en mode batch (UC4.3) et ne vérifier que l'état final — perdant toute visibilité sur l'état intermédiaire entre deux commandes. R26 ajoute un troisième mode qui exécute le vrai chemin `line_parse_cmd()` → `line_dispatch()` → `line_cmd_xxx()` **une commande à la fois**, avec assertions entre chaque appel.

**API (`line.h`)** :
- `line_context_t.bDebugSteps` (`st_bool_t`) : bascule le mode pas-à-pas. `ST_FALSE` par défaut (comportement UC4.3 inchangé : `line_run()` avec `szScriptFile` renseigné exécute tout le script en une seule fois).
- `line_enable_script_debug()` / `line_disable_script_debug()` : activent/désactivent `bDebugSteps` sur le contexte global `g_line_ptCtx`.
- Champs internes `iScriptLine` (compteur de ligne) et `pfScript` (handle de fichier persistant entre les appels) — non manipulés directement par les tests, gérés par `line_exec_script()`.

**Contrat comportemental** (`line_exec_script()` dans `line.c`) :
- `bDebugSteps == ST_FALSE` : une seule invocation de `line_run()` lit et dispatche **tout** le fichier jusqu'à EOF ou `bRunning == ST_FALSE`, ferme le fichier, retourne. Comportement UC4.3 `--script` d'origine, inchangé.
- `bDebugSteps == ST_TRUE` : chaque invocation de `line_run()` lit et traite **une seule ligne** du script puis retourne — y compris les lignes de commentaire (`#...`) ou vides, qui sont silencieusement ignorées mais consomment quand même un appel (un appel = une ligne physique du fichier, jamais zéro). Cela permet d'intercaler des `UC_TEST`/`UC_CHECK` sur `ptCtx->ptXxxCtx` entre chaque commande dispatchée.
- L'appel suivant la dernière ligne du script ferme le fichier, remet `iScriptLine` à 0 et repasse `bDebugSteps` à `ST_FALSE` automatiquement — un test doit vérifier cette désactivation automatique comme dernière assertion du groupe (cf. `use_case_02.c:139`).

**Helpers de test (`use_cases.h`)** — remplacent le pattern `write_test_script()` copié-collé de `use_case_04_3.c` par des macros réutilisables pour construire un script de test jetable colocalisé dans `use_cases/UCnn/` :
```c
UC_SCRIPT_CREATE(szPath, sizeof(szPath), "use_cases/UC02/trace_dispatch.txt", pF);
UC_SCRIPT_ADD_LINE(pF, "trace\n");
UC_SCRIPT_CLOSE(pF);
```

**Quand utiliser R24/R25 (injection de champ) vs R26 (script debug pas-à-pas)** :
- R24/R25 (forcer un champ → appeler → vérifier → restaurer) : test ciblé d'une fonction/module isolé, le plus rapide à écrire — reste la technique par défaut.
- R26 : le test porte spécifiquement sur le chemin de dispatch console lui-même (`line_parse_cmd`/`line_dispatch`/`line_cmd_xxx`) et l'état intermédiaire entre commandes est significatif. Remplace les anciens groupes `[S]` Skipped/`TEST_MANUAL` de dispatch de commande hérités de l'ère R23 (voir Group 5 pré-Test-Strategy-Change-12 de `use_case_02.c`, aujourd'hui disparu).

**R27 — Stratégie de test « D2D spy » : remplacer les vérifications GUI manuelles `[S]` par une capture automatisée des appels de rendu** *(établie 2026-07-17, appliquée à `use_case_03.c`)*

Contexte : jusqu'à présent, une assertion portant sur le contenu *visuel* réellement dessiné dans une fenêtre D2D (texte affiché, rectangle rempli, couleur, position) ne pouvait être vérifiée qu'à l'œil via `TEST_MANUAL`/`[S]` (R16) — `make tests` ne pouvait constater que l'appel `renderer_draw_text()` etc. avait été fait sans savoir avec quels paramètres. R27 ferme cet écart pour le backend Windows en interceptant chaque primitive `renderer_platform_*` juste avant l'appel D2D réel et en enregistrant ses paramètres dans un ring buffer inspectable depuis `use_case_NN.c`.

**Principe** : `win_d2d_ctx_t` porte un tableau `pD2DSpies[WIN_D2D_SPY_MAX_ENTRIES]` (`win.h`) rempli par des helpers statiques `win_D2D_spy_clear/fill_rectangle/draw_rectangle/draw_line/draw_text()` (`win_D2D.c`), appelés uniquement quand `ptCtx->bActiveSpies` est vrai — donc sans coût en exécution normale. Chaque entrée est une structure typée (`win_D2D_spy_draw_text_t`, `..._clear_t`, `..._fill_rectangle_t`, `..._draw_rectangle_t`, `..._draw_line_t`) taguée avec un magic + `st_object_t` (même convention `CHECK_OBJ`/`UC_CHECK_OBJ` que le reste du projet), copiant exactement les paramètres reçus par la primitive `renderer_platform_*` correspondante (rect, couleur, police, alignement, épaisseur de trait…).

**API de test (`win.h`)** — mise à jour 2026-07-24, cette liste doit rester synchronisée avec `win.h` (5 fonctions déclarées à ce jour) :
- `win_D2D_spy_reset(ptD2D)` — vide le ring buffer et remet `uiSpiesCount` à 0. À appeler juste avant le `gui_invalidate()`/repaint sous test, pour ne capturer que les appels de cette passe.
- `win_D2D_get_spy(iIndex, ptD2D, type)` — retourne l'entrée à `iIndex` si son `st_object_t` correspond à `type`, sinon `NULL`. `iIndex == -1` : recherche la dernière entrée du buffer qui correspond au `type` demandé (utile pour retrouver, par ex., le dernier `DrawText` d'une passe de rendu qui a dessiné plusieurs éléments).
- `win_D2D_spy_find_text(szNeedle, ptD2D)` — raccourci sur `win_D2D_get_spy` pour le cas `DrawText` : retourne l'index (0-based) du premier spy dont `wcText` contient `szNeedle`, ou `-1` si aucun/`szNeedle == NULL`. C'est la fonction la plus utilisée dans `use_case_04.c` (ex. `win_D2D_spy_find_text("visible_dir", ptD2D)`).
- `win_D2D_spy_find_fill_rect_color(fR, fG, fB, fA, ptD2D)` — index du dernier spy `FillRectangle` dont la couleur correspond exactement aux 4 composantes données (comparaison exacte fiable car les couleurs sont des littéraux `float` statiques dans le `.c` testé), `-1` sinon. Utile pour vérifier qu'une des trois couches de sélection (vert P11 / violet P14 / bleu curseur) a bien été dessinée.
- `win_D2D_spy_count_fill_rect_color(fR, fG, fB, fA, ptD2D)` — même correspondance de couleur que ci-dessus, mais retourne le nombre total de spies correspondants (utile pour vérifier qu'une couleur n'apparaît plus après une désélection, ex. `TC-DIR-090`).

**Séquence de test type** (voir `use_case_03.c` groupe `[SPY]`) :
```c
win_D2D_spy_reset(ptD2D);
gui_invalidate(hWnd);
platform_sleep_ms(100);  /* laisser la fenêtre repeindre complètement */

const win_D2D_spy_draw_text_t *ptTxtSpy =
    (win_D2D_spy_draw_text_t *)win_D2D_get_spy(-1, ptD2D, ST_WIN_D2D_SPY_DT);
UC_TEST("[N] (TC-RND-063) Spied text is \"ST4Ever UC3\"",
        ptTxtSpy != NULL && wcsstr(ptTxtSpy->wcText, L"ST4Ever UC3") != NULL);
```

**Portée et limites** :
- Spécifique au backend Windows (`win_D2D.c`) — un backend X11 Linux futur devra implémenter son propre mécanisme de spy équivalent (même principe : capturer juste avant l'appel graphique réel, sous un flag actif uniquement en test) pour bénéficier de la même stratégie côté Linux.
- Ne remplace pas `make manual` pour tout ce qui reste irréductiblement visuel (rendu de police, anti-aliasing, ergonomie perçue) — R27 couvre les *paramètres* envoyés au backend, pas le rendu pixel final.
- Ne dispense pas de vérifier que la fenêtre s'est bien ouverte et a bien reçu l'événement `GUI_EVT_PAINT` (toujours via l'API `gui_*` publique) avant d'inspecter les spies.

**Règle d'application pour les `use_case_NN.c` futurs** : quand un groupe de tests existant est étiqueté `[S]`/`TEST_MANUAL` uniquement parce qu'il vérifie un rendu D2D (texte/rect/ligne/couleur/position), migrer vers `[N]`/`[R]` avec la stratégie D2D spy plutôt que de le laisser en validation manuelle — suivre la procédure de migration R25 (identifier les fonctions testées, tagger la source `[SPY]N`/`[D2D]N`, réécrire le test avec `Code Coverage:`/tag inline/`INTENT`). Rester en `TEST_MANUAL` uniquement pour ce que R27 ne peut pas couvrir (cf. limites ci-dessus).

**R28 — Injection d'événements UI Win32 réutilisable : `win_evt_send_*()` + délai configurable par fenêtre** *(établie 2026-07-17, appliquée à `use_case_04.c`)*

Contexte : `use_case_04.c` avait initialement 6 helpers `static` (`uc04_send_key/char/click/wheel/ctrl_space/alt_key()`) dupliquant le boilerplate Win32 (`SendMessageA(WM_KEYDOWN/WM_CHAR/WM_LBUTTONDOWN/WM_MOUSEWHEEL)`, `keybd_event()` pour les chords CTRL/ALT bracketés) pour piloter le vrai `WndProc` d'une fenêtre GUI ouverte, exactement comme R27 le fait pour les spies D2D côté rendu. Ces helpers ne sont pas spécifiques à `dir.c` — toute future vue (`edit`, `mount`, `execute`…) aura besoin d'injecter les mêmes événements Win32 dans ses propres tests.

**Principe** : les helpers sont relocalisés dans `win_gui.c` sous le nom `win_evt_send_*()` (préfixe reconnaissable, symétrique de `win_D2D_spy_*()` en R27) et prennent un `struct gui_window_s *ptWnd` — pas un `HWND` brut — pour rester au niveau d'abstraction portable déjà utilisé par le reste du fichier (`gui_platform_get_native_handle()` est appelé en interne). Chaque fonction retourne `st_error_t` (convention §4.4) : `ST_ERROR` si `ptWnd` est `NULL` ou n'a pas de handle natif.

**Délai configurable (`gui_backend.h`)** : chaque `win_evt_send_*()` dort `ptWnd->uiEventDelayMs` millisecondes après l'événement injecté, au lieu d'un `platform_sleep_ms(10)` figé en dur. Le champ `uiEventDelayMs` est un "test-related context variable" de `struct gui_window_s` (même catégorie que `bActiveSpies`), initialisé à `GUI_DEFAULT_EVENT_DELAY_MS` (10 ms) dans `gui_open_window()`. Un test peut l'écraser directement (accès white-box, même pattern que `ptGUICtx->bActiveSpies = ST_TRUE;`) pour accélérer ou ralentir sa séquence d'événements :
```c
ptWnd->uiEventDelayMs = 2;   /* accélère une longue séquence de touches */
```

**API (`win.h`)** — mise à jour 2026-11-11, cette liste doit rester synchronisée avec `win.h` (8 fonctions déclarées à ce jour) : `win_evt_send_key(ptWnd, iVk)`, `win_evt_send_char(ptWnd, cChar)`, `win_evt_send_click(ptWnd, iX, iY)`, `win_evt_send_wheel(ptWnd, iNotches)`, `win_evt_send_ctrl_key(ptWnd, iVk)`, `win_evt_send_alt_key(ptWnd, iVk)`, `win_evt_send_shift_key(ptWnd, iVk)` (ajoutée UC8, `[EVT]8`, pour la sélection SHIFT+flèche d'`edit_txt.c`), `win_evt_send_resize(ptWnd, iWidth, iHeight)`. Les deux `_ctrl_key`/`_alt_key` sont génériques (n'importe quel `iVk`, pas seulement `VK_SPACE`/`VK_LEFT`/`VK_RIGHT`) — contrairement aux anciens helpers `use_case_04.c` taillés sur mesure pour un seul appelant. `win_evt_send_resize()` injecte un vrai `WM_SIZE` (celui qu'envoie Windows au redimensionnement/maximize/restore) — utilisé par `use_case_04.c` pour forcer un nombre de lignes visibles réduit avant de tester la pagination par scroll (cf. `[EVT]7`).

**Tags `[EVT]N`** : chaque fonction porte un tag `-- [EVT]N. ... --` dans `win_gui.c`, recopié inline dans `use_case_NN.c` à son premier point d'usage (même convention que `[SPY]N` en R27) — cf. `use_case_04.c` groupe 4 pour l'exemple de référence.

**Portée et limites** :
- Spécifique au backend Windows (`win_gui.c`) — un backend X11 Linux futur devra implémenter son propre `win_evt_send_*()` équivalent dans `lx_gui.c` pour bénéficier de la même stratégie côté Linux (cf. limite similaire en R27).
- Ne couvre que les événements déjà nécessaires (clavier simple, CTRL/ALT+touche, clic gauche, molette) — un nouveau type d'événement (clic droit, drag, resize…) s'ajoute à `win_gui.c` avec un nouveau tag `[EVT]N+1`, jamais dupliqué localement dans un `use_case_NN.c`.

**Règle d'application pour les `use_case_NN.c` futurs** : ne jamais recréer un helper `static uc0N_send_xxx()` local pour injecter un événement Win32 déjà couvert par `win_evt_send_*()` — l'appeler directement. Si un nouveau type d'événement est nécessaire, l'ajouter à `win_gui.c` (avec son tag `[EVT]N` et sa doc dans `win.h`) plutôt que de le dupliquer dans le fichier de test. R23 à R28 forment ensemble la stratégie de test complète du projet (script debug pas-à-pas, tagging incrémental, D2D spy, injection d'événements) — s'y référer comme un tout lors de la reprise d'un nouveau contexte de conversation.

**R29 — Auto-fermeture d'une vue GUI (ESC/croix) : `gui_is_window_open()` + réconciliation par module, jamais par free() croisé entre threads** *(établie 2026-07-20, corrige BUG-13 — dir/mount/edit_txt/edit_hex/exec/trace)*

Contexte : `gui_request_close()` (P9, non-bloquant) ne fait que poster `WM_CLOSE` ; le thread fenêtre traite `WM_DESTROY` → `bOpen = ST_FALSE` → `GUI_EVT_CLOSE` (qui ne détruit que le renderer) → le thread se termine. Rien ne rappelle jamais le `<module>_close()` complet (celui qui libère l'arbre/les buffers, appelle `gui_close_window()` et met à `NULL` le pointeur possédé par la console) — ce dernier n'est déclenché que par une fermeture explicite côté console (relance de la commande, ou `shutdown`). Résultat avant correctif : `g_line_ptCtx.ptDirView` (et l'équivalent pour mount/edit_txt/edit_hex/trace/exec) reste un pointeur valide vers une structure orpheline après un ESC dans la fenêtre elle-même — fuite mémoire et état console incohérent (ex: `trace_is_open()` répond encore `ST_TRUE`).

**Mécanisme retenu** (poll plutôt que callback traversant les threads — `gui_close_window()` étant déjà idempotent sur une fenêtre déjà auto-fermée, aucun `free()` n'a besoin de migrer vers le thread fenêtre) :

1. **`gui_is_window_open(hWnd, pbOpen)`** (`gui.h`/`gui.c`, tag `[GUI]12`) — accesseur exposant `struct gui_window_s.bOpen`, jusque-là privé à `gui_backend.h`. Même esprit de factorisation que `gui_handle_resize_event()` (R_ resize) : un point de vérité partagé plutôt que six copies de la même relecture de champ.
2. **`line_reap_closed_views()`** (`line.c`, tags `[LINE]23`/`[LINE]24`, statique) — appelée en tête de `line_dispatch()` (donc à chaque commande console, y compris en mode script/debug-step R26) : vérifie `gui_is_window_open()` sur `ptDirView`/`ptEditTxtView`/`ptEditHexView`/`ptMountView` et appelle `dir_close()`/`edit_txt_close()`/`edit_hex_close()`/`mount_view_close()` si la fenêtre s'est auto-fermée, puis délègue à `trace_reap_if_closed()` et `exec_reap_if_closed()` pour les deux modules à état privé (singleton) qui ne passent pas par un pointeur de `line_context_t`.
3. **`trace_reap_if_closed()`** (`trace.c`/`trace.h`) et **`exec_reap_if_closed()`** (`exec.c`/`exec.h`) — chaque module vérifie sa propre fenêtre "maître" (`g_trace_ptCtx.ptView->hWnd`, `g_exec_ptCtx.tState.hMonWnd`) et appelle son propre `_close()` complet (`trace_gui_close()`, `exec_close()`) si elle s'est auto-fermée. `exec_close()` referme déjà les 5 fenêtres de la session (Mon/Cpu/Mem/Asm/Scr) et joint le thread CPU — la réconciliation ne fait que fournir le déclencheur manquant.

**Pourquoi un poll côté console et pas un callback dans le thread fenêtre** : tous les `free()`/`gui_close_window()` du projet s'exécutent aujourd'hui sur le thread console (R4 : chaque vue tourne dans son propre thread, la console pilote via des commandes). Faire le `free()` complet directement dans `GUI_EVT_CLOSE` (thread fenêtre) aurait fonctionné mais aurait introduit une première libération cross-thread dans tout le projet, sans bénéfice réel puisque `gui_close_window()` gère déjà proprement le cas "déjà fermé" (vérifie `bOpen` avant de re-poster `WM_CLOSE`, joint un thread déjà terminé sans blocage). Le poll garde 100 % des `free()` sur le thread console, comme partout ailleurs.

**Limite connue, non couverte par ce correctif** : `mount_view_close()` referme déjà en cascade ses vues hex enfants (`ptBootHexView`/`ptFileHexView`, P38/P41) — mais seulement quand `mount_view_close()` est appelée. Si l'utilisateur ESC uniquement la vue hex enfant en laissant `mount` ouverte, la même classe de fuite existe *au niveau de `mount.c` lui-même* (pas au niveau console). Non traité ici — `mount.c` a son propre thread fenêtre avec un tick de paint régulier qui pourrait porter la même réconciliation en interne si le besoin se confirme.

**Rollout** : appliqué immédiatement aux 6 modules identifiés (dir, mount, edit_txt, edit_hex, exec, trace) même si seul `use_case_04.c` est migré vers R23-R28 à ce jour (2026-07-20) — les `use_case_NN.c` de mount/edit_txt/edit_hex/exec/trace (UC8, UC9, UC18.1, UC25A/25B) n'ont pas encore de test dédié à cette réconciliation ; toute régression sera visible lors de leur migration ultérieure (cf. R25).

**Règle d'application pour les futurs modules de vue GUI** : tout nouveau module qui possède un pointeur de vue (dans `line_context_t` ou en singleton propre) doit exposer un chemin de réconciliation symétrique — soit via `line_reap_closed_views()` s'il est possédé par la console, soit via son propre `<module>_reap_if_closed()` s'il gère un état privé (singleton) — jamais un nouveau poll ad hoc dupliquant `gui_is_window_open()`.

## 6. Use Cases

Les étapes de développement fonctionnelles sont formalisées en Use Cases, permettant de développer et valider chaque cas d'usage de l'application et d'enrichir le projet avec de plus amples détails, dont les recommendations Claude AI de la section 4, et planifier le reste des Use Cases en TODO/stubs dans le projet. La liste actuelle des Use Cases est:

| # | Commande(s) | Description | Valide |
|---|---|---|---|
| UC1 | `help`, `quit`, `trace -t` | Prototype complet, stubs, console + trace fonctionnels | ✓ VALIDÉ 2026-05-30 |
| UC2 | `trace on/off/toggle` | Gestion complète de la trace console | ✓ VALIDÉ 2026-05-30 |
| UC3.1 | GUI infra | msg_queue (portable) + win_gui.c window/thread/WndProc + gui_platform_* | ✓ VALIDÉ 2026-05-30 |
| UC3.2 | GUI render | win_D2D.c (Direct2D COM pur C) + renderer.c portable | ✓ VALIDÉ 2026-05-30 |
| UC3.3 | `dir` | dir.c : scan FS + arbre + rendu D2D + clavier/souris/scroll/sélection + line_cmd_dir | ✓ VALIDÉ 2026-05-31 |
| UC4.1 | UX dir + make manual | `gui_request_close()` non-bloquant + ESC/←/→/ESPACE séparés de ENTER + filtre `.*` + `dir -a` + focus auto + `TEST_MANUAL` + `make manual` | ✓ VALIDÉ 2026-05-31 |
| UC4.2 | raw input | `console.h` (CON_KEY_*) + pipe/VT100 mintty (R21) + Win32 cmd.exe + `line_read_rich()` : insert/←/→/Home/End/Del/Backspace, CTRL shortcuts, ESC + `make manual UC=XX` | ✓ VALIDÉ 2026-06-01 |
| UC4.3 | complétion + historique + extras | Historique ↑↓ circulaire + `~/.st4ever_history` + tab-completion commandes/chemins + ghost-text DIM + prompt contextuel `[T][file]` + `colors on/off` + `--script file` + mutex `ptSelectedMutex` + `line_set/get_selected()` | ✓ VALIDÉ 2026-06-01 |
| UC4.4 | trace view GUI | Fenêtre `GUI_WND_TRACE` D2D : scroll texte append-only, couleurs par niveau ; `trace.c` ring buffer + mutex + garde réentrante ; suppression TODO(UC3)/TODO(UC3.3) | ✓ VALIDÉ 2026-06-01 |
| UC5 | `where`, `info`, `history` | Répertoire courant + état sélection (where) ; dashboard global état application : cwd, fichier sélectionné, trace, disque monté, binaire chargé (info) ; **P8** : `SetConsoleTitleA` statut automatique ; **P21** : touche `H` toggle hidden dans vue dir ; **P22** : F5 refresh vue dir ; **P23bis** : TAB préfixe commun avant cycle ghost ; **P24** : `colors auto` via `isatty()` au démarrage ; **P25** : commande `history [N]` ; **P27** : `trace clear` ; **P28** : `trace level trace\|info\|error` filtre vue | ✓ VALIDÉ 2026-06-01 |
| UC5-bis | prefs | Module `prefs.c` : lecture/écriture `%APPDATA%\ST4Ever\prefs.ini` ; mémorisation position/taille fenêtres par type (P7) — **différé après UC10** : les types de vues (edit hex, edit txt, disassembly) doivent être stables avant de persister leurs positions | save/restore position fenêtre dir/edit |
| UC6 | plateforme | Abstraction fichiers : open/read/write/stat/mkdir, listing répertoire | ✓ VALIDÉ 2026-06-01 |
| UC7 | `load` | Chargement fichier texte/binaire, détection type, buffer mémoire ; indicateur visuel sélection active dans vue `dir` (P11 : couleur secondaire sur ligne sélectionnée, ≠ highlight navigation) | ✓ VALIDÉ 2026-06-01 |
| UC8 | `edit` texte | Vue éditeur texte D2D : scroll, numéros de ligne, sélection, clipboard, sauvegarde ; `GUI_MOD_*` + `uiMods` dans `gui_event_t` ; API clipboard `gui_clipboard_set/get_text` ; BUG-10 LF-only fix (`bEndOfBuf`) ; `edit backup [on\|off]` + `_YYYYMMDD_HHMMSS.bak` (UFR-EDT-007) | ✓ VALIDÉ 2026-06-02 + bak 2026-06-11 |
| UC9 | `edit` hex | Vue hex+ASCII D2D : adresses, 16 bytes/row, zones HEX/ASCII (TAB), édition nibble+byte, clic souris, CTRL+S save | ✓ VALIDÉ 2026-06-02 |
| UC10 | `edit` | Vue intégrée hex+ASCII+désasm en colonnes synchronisées | ✓ VALIDÉ 2026-06-02 |
| UC11 | interne | Désassembleur 68000 : MOVE/MOVEQ/LEA/CLR/EXG/SWAP/PEA | ✓ VALIDÉ 2026-06-03 |
| UC12 | interne | Désassembleur : ADD/SUB/CMP/MUL/DIV/AND/OR/EOR/NOT/NEG | ✓ VALIDÉ 2026-06-03 |
| UC13 | interne | Désassembleur : shifts, rotations, BTST/BSET/BCLR/BCHG | ✓ VALIDÉ 2026-06-03 |
| UC14 | interne | Désassembleur : BRA/BSR/Bcc/JMP/JSR/RTS/RTR/RTE/TRAP | ✓ VALIDÉ 2026-06-03 |
| UC14A | interne | Désassembleur : MOVEM.W/L + Scc (16 cond) + DBcc/DBRA (16 cond) + MOVE to/from SR/CCR | ✓ VALIDÉ 2026-06-17 |
| UC14B | interne | Désassembleur : TAS + NBCD + CHK.W + SBCD + ABCD + MOVEP.W/L — DC.W 124→20 dans torture test UC15A | ✓ VALIDÉ 2026-06-17 |
| UC15 | interne | Format PRG : parser header + sections + fixups + chargement mémoire ST | ✓ VALIDÉ 2026-06-03 |
| UC16 | interne | Image `.st` : lecture/écriture raw + FAT12 | ✓ VALIDÉ 2026-06-04 |
| UC15A | interne | Torture test désassembleur : SOURCE.PRG (DEVPAC3, ATARI ST réel) vs disasm_range() — 2525 instructions, DIFF=0 ; 5 bugs disasm corrigés — **devenu `use_case_15.c` le 2026-11-11** (comparateur strict, DC.W 20→0 via `[DISASM]185-189`, voir §7 « Session 2026-11-11 (suite 2) ») | ✓ VALIDÉ 2026-06-06 ; migré R23-R28 2026-11-11 (en relecture) |
| UC17 | interne | Image `.msa` : décompression/compression RLE | ✓ VALIDÉ 2026-06-06 |
| UC18.1 | `mount`, `umount` | Vue D2D `GUI_WND_MOUNT` : liste FAT12 + panneau propriétés ; `mount_view_open/close/add_file` ; `line_cmd_mount/umount` ; `gui_find_window_by_type` | ✓ VALIDÉ 2026-06-06 |
| UC18.2 | `mount`, `dir` | P10 historique navigation dir (ALT+←/→) ; P14 multi-select CTRL+ESPACE (violet) ; P34 BPB géométrie lecture seule ; P36 suppression /112 en-tête ; P37 Bootable WD1772 ; P38 touche B → bootsector hex | ✓ VALIDÉ 2026-06-06 |
| UC19 | `umount` | Démontage + dialog save .st/.msa/répertoire (P35) ; status bar mount (P39) ; progression copie (P40) | ✓ VALIDÉ 2026-06-07 |
| UC20 | `image` | Création .st / .msa depuis le contenu monté ; Enter → hex dans mount (P41) ; `mount_make_bootable()` touche F (P37 write) | ✓ VALIDÉ 2026-06-07 |
| UC20A | `st2msa`, `msa2st` | Conversion batch .st↔.msa (P42) : `--all` traite tous les fichiers du répertoire `dir`, `--dir <path>` répertoire explicite, `-r` récursif sous-répertoires | ✓ VALIDÉ 2026-06-07 |
| UC21 | interne | CPU 68000 : registres + MOVE/MOVEQ/LEA/CLR/SWAP | ✓ VALIDÉ 2026-06-07 |
| UC22 | interne | CPU 68000 : ADD/SUB/CMP/AND/OR/EOR/shifts | ✓ VALIDÉ 2026-06-08 |
| UC23 | interne | CPU 68000 : BRA/BSR/Bcc(14 cond) + NOP/STOP/RTE/RTS/RTR/TRAP/LINK/UNLK/JSR/JMP + Scc/DBcc + cpu_raise_exception | ✓ VALIDÉ 2026-06-08 |
| UC23-bis | interne | CPU 68000 : MOVEM (save/restore registres, -(An)/(An)+) + ADDA.W/SUBA.W | ✓ VALIDÉ 2026-06-08 |
| UC24 | interne | Memory map ST + registres HW stubs (Shifter, MFP, YM2149) | ✓ VALIDÉ 2026-06-08 |
| UC24A | interne | Sector Fingerprint Engine : vecteur 24D + cosine pondéré + DB seeds/build/load/save + signatures packers | ✓ VALIDÉ 2026-06-08 |
| UC24B | `edit` hex | **P46** — Coloration sémantique secteurs dans hex_edit : passe `sector_classify()` à l'ouverture → `aeSecType[iSectorCount]` dans `edit_hex_view_t` → teinte fond par type (boot/FAT/dir/BSS/code/packer) dans `ehex_render()`. Fichiers clés : `src/edit_hex.c`, `src/edit_hex.h`, `src/sector_analyze.h`. Aucun nouveau module. | ✓ VALIDÉ 2026-06-08 |
| UC24C | `edit` hex | **P47+P48** — JSON annotation (`<basename>.json` colocalisé avec `.st`) + bandeau contextuel : nouveau module `src/image_annot.c`/`.h` (`image_annot_load/save`), champ `labels[]`/`labeled_sectors[]` ; bandeau `HEXED_BAND_H` px en bas de hex_edit (`edit_hex_render_band()`) : type/score secteur courant, BPB décodé si valide (FAT1/FAT2/root dir/data LBA), zone notes éditable CTRL+S → JSON. Dépend de UC24B. | ✓ VALIDÉ 2026-06-09 |
| UC24D | `edit` hex | **P49** — Labels cliquables dans le bandeau → navigation adresse : labels JSON + auto-labels BPB (`FAT1`, `FAT2`, `Root dir`, `Data`) cliquables → `edit_hex_set_cursor_pos(lba*512+offset)`. Dépend de UC24C. | ✓ VALIDÉ 2026-06-09 |
| UC24E | console | **P50/P51/P52/P54/P55/P56** — Évolutions console : `dir --select` headless + commande `script <file>` interactive + CTRL+O→mount + `edit --hex/-h` force hex + suppression `umount` (remplacé par image/ESC) + `image --dir` extraction image→répertoire | ✓ VALIDÉ 2026-06-10 |
| UC24F | `mount` | **P53** — Navigation arborescente vue mount : `image_st_mkdir()` + `image_st_list_dir()` + `image_st_write_file_in_dir()` + récursivité `mount_dir_cb()` 1 niveau + ENTER/LEFT nav + extraction subdirs `mount_save_image()` | ✓ VALIDÉ 2026-06-10 |
| UC24G | `trace`, `image`, `dir` | **P57** `trace level all\|info\|error\|todo` incrémental + **P58** `image --in/--out` explicites + **P60** sélection simple/multi exclusives dans vue dir — Phase 2 : DOC-01 (UFR-CON-099..105→SW reqs) + DOC-02 (§1.5 SR.md→derived reqs) | ✓ VALIDÉ 2026-06-10 |
| UC25A | `execute` | Moteur d'exécution pas-à-pas `exec.c` (thread CPU + mutex + BP×8 + STEP/RUN/PAUSE/STOP) + `exec_mon.c` (vue monitor F5/F6/F7/F8/B/C) + `exec_cpu.c` (D0-D7/A0-A7/PC/SSP/SR) + `line_cmd_execute()` | ✓ VALIDÉ 2026-06-11 |
| UC25B | `execute` | Vue mémoire `exec_mem.c` (dump RAM paginé + navigation) + vue désassembleur `exec_asm.c` (colonnes hex+disasm synchronisées avec PC highlight) | ✓ VALIDÉ 2026-06-11 |
| UC26 | interne | Shifter : moteur rendu bitplanes→RGB32 (low/med/high res, palette 16 couleurs, `shifter_render()`) | ✓ VALIDÉ 2026-06-11 |
| UC27 | `execute` | Vue écran D2D `exec_screen.c` (640×400) + `renderer_platform_draw_bitmap()` BGRA nearest-neighbour + aspect-ratio scale + `hScrWnd` dans exec_state_t | ✓ VALIDÉ 2026-06-11 |
| UC28 | interne | Line-A traps + registres Shifter/YM2149 minimaux | ✓ VALIDÉ 2026-06-12 |
| UC29 | interne | XBIOS/GEMDOS minimaux (palette, écran base, VBL wait) + PUT_PIXEL ($A001) | ✓ VALIDÉ 2026-06-12 |
| UC30A | interne | Assembleur DEVPAC3 — infrastructure : lexer + table de symboles + moteur 2 passes + directives (`SECTION`, `DC.B/W/L`, `DS.B/W/L`, `EVEN`, `EQU`, `END`) + sortie PRG header + fixup table. **⚠ À FAIRE pendant la campagne R25 (migration de `use_case_30A.c`, décision Tonton 2026-11-11) : corriger A2** — `as_eval` n'évalue juste que `label ± const` (`DC.W 6-2` → `0006`, `DC.W 2*3` → `0002`, en silence) → évaluateur `+ - * / ( )` complet, erreur sur toute expression non reconnue (§7 « Session 2026-11-11 (suite 2) ») | `.S` données pures → `.PRG` valide |
| UC30B | interne | Assembleur DEVPAC3 — encodeur EA (12 modes) + MOVE.B/W/L/MOVEA/MOVEQ/LEA/CLR/SWAP byte-exact DEVPAC3 + CRLF fix + MOVEQ signé + round-trip fermé. **⚠ À FAIRE pendant la campagne R25 (migration de `use_case_30B.c`, décision Tonton 2026-11-11) : corriger A1** — *tout* symbole non défini dans un EA vaut 0 sans erreur (`LEA zz(PC),A0` → `41FA FFFE`, `MOVE.W #undefsym,D0` → `303C 0000`) → erreur « undefined symbol » + symboles insensibles à la casse comme DEVPAC3 (§7 « Session 2026-11-11 (suite 2) ») | ✓ VALIDÉ 2026-06-13 (A1 ouvert) |
| UC30C | interne | Assembleur DEVPAC3 — ALU + flux : `ADD/SUB/CMP/AND/OR/EOR` + variantes immédiates + `ADDQ/SUBQ` + `NEG/NOT/TST/EXT` + `BRA/BSR/Bcc(14)` + `NOP/RTS/RTR/RTE/STOP/TRAP/JMP/JSR/LINK/UNLK` | ✓ VALIDÉ 2026-06-13 |
| UC30D | interne | Assembleur DEVPAC3 — shifts + misc : `ASL/ASR/LSL/LSR/ROL/ROR/ROXL/ROXR` + `BTST/BSET/BCLR/BCHG` + `MOVEM.W/L` + `ADDA/SUBA` + `MULU/MULS/DIVU/DIVS` + `ADDX/SUBX` + `Scc/DBcc` + `EXG/PEA` | ✓ VALIDÉ 2026-06-14 |
| UC30E | interne | Assembleur DEVPAC3 — torture test : SOURCE.S (4072 lignes) → SOURCE.PRG byte-exact — 4 bugs corrigés : CCR/SR, EXG An↔Am, BTST ext words, header PRG size — 8 tests PASS | ✓ VALIDÉ 2026-06-14 |
| UC30F | interne | Désassemblage GEN.TTP (assembleur DEVPAC3 d'origine, 68000 pur ~1988) — annotation des blocs fonctionnels (lexer, symbol table, encodeur EA) + comparaison architecturale avec UC30A-E + extraction patterns 68000 pour UC103 | ◐ **Phase 1 seulement** (outillage, 2026-06-14) — `GEN_DISASM.md` + `use_case_30F.c` + `GEN_DISASM.s` (23078 instr.) + `GEN_STRINGS.txt` + `GEN_RELOC.txt` + `GEN_HEADER.txt` ; `GEN_DISASM_annotated.s` = sortie automatique UC30G. **Non fait** (constat 2026-11-11) : annotation manuelle Phases A-H, comparaison architecturale (§6 de `GEN_DISASM.md`), extraction des patterns (§7) — **déporté dans un projet "quick and dirty" séparé** (décision 2026-11-11, voir §7 "Session 2026-11-11") ; UC30F clos sur sa Phase 1 |
| UC30G | interne | Moteur d'annotation désassemblé 68000 — `annotate.h/c` pipeline 6 passes (réalignement EVEN pads, fixup labels, sub_/loc_/bra_, 9 patterns prologue/épilogue/retour) + `annot_db_t` + `annot_fix_region_t` + émission avec substitution fix regions — génère `GEN_DISASM_annotated.s` (1.4 Mo) | ✓ VALIDÉ 2026-06-18 — 18 tests PASS (14N+4R) 0 fail |
| UC31 | interne | Corrections techniques accumulées pendant la campagne de tagging R25 (`use_case_00.c`→`use_case_NN.c`, un groupe de test à la fois) — bugs/incohérences repérés en cours de route mais différés pour ne pas interrompre la stratégie de test (liste : voir §7, propositions taguées "UC31") + Étape 2 de la migration API fichiers (`file_backend.h`/`win/win_file.c` posés en Étape 1, session 2026-07-26 — voir §7 "file.c/dir.c backend split" ; reste : router `line.c`, `trace.c`, `edit_txt.c`, `annotate.c/.h`, `as.c`, `image_annot.c`, `sector_analyze.c` vers l'API `file.c` au lieu de `fopen`/`fread` directs) + fiabilisation du flake UC02 `TC-TRC-061..064` (attente active des spies au lieu du délai fixe de 30 ms, voir R25.1) + caractérisation du flake UC04 `dir` (observé 2026-11-11 sur 6 exécutions successives : 4 en échec — 2 à 19 échecs variables, dont `TC-DIR-049/050/053/099` — et 2 sans ligne de résultat ; puis 4 passes consécutives ; module sans lien avec le code modifié ce jour-là — test GUI sensible au timing/focus). Traité **après** que tous les groupes de tests existants aient été migrés vers R23/R24/R25, **avant** UC101 | liste de correctifs appliqués + tests associés à jour, `make tests` 0 warning/0 failure ; `fopen`/`opendir` directs éliminés des 10 fichiers restants |
| UC32 | interne | Dissolution de `load.c` (P73, §7) : le module n'a jamais été un wrapper portable (contrairement à `gui.c`/`renderer.c`/`file.c`) ni une vue (contrairement à `edit_*.c`/`exec_*.c`) — c'est un pont file-system↔RAM ST devenu redondant avec `line_cmd_execute()` qui appelle déjà `load_file()` en interne avant `exec_open()`. Répartir : parsing PRG/fixups + placement RAM → `ST.c` (ou loader dédié appelé par `exec_open()`), sémantique GEMDOS `Pexec`-like → `tos.c`, glue commande/messages → `line.c`. Objectif : `execute` déclenche le chargement implicitement (comme un vrai TOS), `load` disparaît comme commande autonome à terme. Périmètre et découpage précis à définir en Phase 1 de cet UC | `load.c` dissous ou réduit à un détail d'implémentation interne ; `execute` fonctionne sans commande `load` préalable ; `make tests` 0 warning/0 failure |
| UC33 | interne | Injection de frappes synthétiques console (P72, §7) : équivalent côté console de R28 (`win_evt_send_key()`) pour tester en boîte noire `console_read_key()`/`line_read_rich()` — un mécanisme de test activé uniquement en contexte de test (mêmes garde-fous que R27/R28, coût nul en exécution normale). Referme la couverture Catégorie 3 actuelle sur `line_history_add()`, `line_complete_cmd_query()`/`line_complete_path_query()`, `line_build_prompt()`/`line_redraw()`/`line_shortcut()`, et la complétion TAB. Périmètre exact (stdin factice vs wrapper `console_read_key_pipe()`/`console_read_key_win32()`) à définir en Phase 1 | mécanisme d'injection en place ; tests dédiés remplacent la rationale Catégorie 3 sur les fonctions listées ; `make tests` 0 warning/0 failure |
| UC34.1 | interne | Moteur de widgets — socle (`src/widgets.c/.h`, squelette posé le 2026-08-22) : arbre parent/enfants réel (aujourd'hui `void *children` seul), cycle de vie create/add_child/destroy récursif, `paint()` du root et du label (taille fixe ou relative au texte via `renderer_get_font_metrics_f()` — R30, bordure optionnelle), destruction de l'arbre dans `gui_close_window()` ; inclut les correctifs W1-W7 de la revue 2026-11-11 (§7). Tests génériques dans `use_case_03.c`, hors de tout GUI ST4Ever (tags `[WID]N`, D2D spy R27) | ✓ Clos 2026-11-11 (WID 100 %, `use_case_03.c` vert, W1-W7 corrigés, relecture validée) |
| UC34.2 | `edit` hex | Migration du bandeau d'info d'`edit_hex.c` (`ehex_render_band()`) vers les widgets UC34.1 — **après** correction de BUG-16 et sous la protection des tests bandeau de `use_case_09.c` (non-régression) | bandeau rendu par widgets ; tests bandeau `use_case_09.c` inchangés et verts |
| UC34.3 | GUIs | Généralisation aux autres vues (dir, mount, edit_txt, exec_*) au cas par cas ; pourrait absorber P75 (audit R30, aujourd'hui rattaché à UC31) | périmètre à définir en Phase 1 |
| UC34.4 | GUIs | Mise à jour de widgets déclenchée par une autre fenêtre (événement/action d'une fenêtre A → widgets d'une fenêtre B) : passage de message vers le thread fenêtre propriétaire (boîte aux lettres par fenêtre, consommée au paint/à l'événement suivant), sans casser la règle « widgets manipulés sur leur seul thread fenêtre » (§7 Arbitrage UC34.1) | mécanisme posé + test inter-fenêtres dans `use_case_03.c` (bac à sable) ; à cadrer quand le premier besoin concret apparaît |
| UC35 | interne | Assembleur DEVPAC3 — compatibilité sources réelles (retours Whatisit, `../Whatisit/whatisit.md` §2 ; analyse §7 « Session 2026-11-11 (suite 2) ») : `Bcc.S` (A3), labels locaux `.xxx` scopés (A4), `DCB` (A5), chaînes `DC.B` (A6), `ORG` (A7), adresse absolue sans suffixe toujours en abs.L (A8 — DEVPAC3 réel : `MOVE.L #1,$00000080` → `23FC 0000 0001 0000 0080`, `as.c` sort `21FC 0000 0001 0080` ; abs.W seulement avec `.W` explicite), sortie binaire brute (A9), contrôle de plage « data too large » comme DEVPAC3 (A10, constaté 2026-11-11 : `as.c` tronque en silence `$FF8200.W` et les déplacements d16(PC)/Bcc.W hors plage, DEVPAC3 refuse `MOVE.W $FF8200.W,D0`) ; aller-retour `SOURCE.PRG` → désassemblage → `as.c` → mêmes octets dans `use_case_15.c` ; 2e source de référence `SOURCE2.S` (idiomes DEVPAC3, assemblée sur ATARI ST réel). A1/A2 (bugs silencieux) **hors UC35** : traités dans la campagne R25 (migration `use_case_30B.c` / `use_case_30A.c`, voir lignes UC30A/UC30B) | **VALIDÉ (création) 2026-11-11** — Tonton Marcel ; critère : `../Whatisit/tools/as_check_all.py` sans contournement A1-A8, aller-retour UC15 byte-exact |
| UC36.1 | `bp`, `log`, `watch`, `execute --headless` | Points d'observation (P76 = Whatisit P1, §7 « Session 2026-11-14 ») : déclencheur PC ou écriture mémoire (crochet `st_write_*`), filtre valeur/compteur, action `stop` ou `log` (CPU non arrêté), capture `b:/w:/l:adr[*n]` + registres horodatée trame/cycle/PC, sortie CSV (format de trace UC39.1), liste dynamique (fin de `EXEC_BP_MAX = 8`), exécution sans fenêtre pilotée par script | **À ARBITRER** (proposé 2026-11-14) ; critère : les deux exemples de `whatisit.md` §8 rejoués sur un PRG de test sans arrêt, CSV conforme, coût nul sans point posé |
| UC36.2 | `execute` | Fenêtre debug en direct : derniers passages des points, valeurs surveillées par trame ; mise à jour depuis le thread CPU (dépend de UC34.4) sur widgets UC34 | **À ARBITRER** (proposé 2026-11-14) ; après UC34.x |
| UC37.1 | interne | CPU 68000 complet : instructions manquantes de `CPU.c` (BTST/BSET/BCLR/BCHG, ABCD/SBCD/NBCD, MOVEP, CHK, TAS, EXG, les 14 `LOG_TODO`) + nombre de cycles par instruction (`TODO(UC22)`, `ulCycleCount` jamais incrémenté) | **À ARBITRER** (proposé 2026-11-14, P78) ; critère : 0 `LOG_TODO` sur le jeu 68000, tests unitaires par famille |
| UC37.2 | interne | Temps et interruptions : cycles → trames PAL (160 256 cycles), VBL autovecteur niveau 4, HBL minimal, MFP 68901 (timers A-D, interruptions niveau 6) à la place des bouchons de `ST.c` ; exécution déterministe (temps = cycles émulés seulement) | **À ARBITRER** (proposé 2026-11-14, P78) |
| UC37.3 | interne | Entrées : ACIA 6850 + IKBD (clavier, joystick) depuis l'hôte et depuis un rejeu (UC38) | **À ARBITRER** (proposé 2026-11-14, P78) |
| UC37.4 | `load --raw` | Disque par paliers : HLE d'abord (`load --raw <fichier> <adresse> [--pc <entrée>]` + interception du chargeur disque d'un jeu par une action `hle` UC36.1 servie depuis l'image `.st`), WD1772 + DMA réel et boot disquette ensuite (lié P63/P64) | **À ARBITRER** (proposé 2026-11-14, P78) ; jalon : Beach Volley (Whatisit) jouable, 21 checksums RAM de `it.c` retrouvés |
| UC38 | `record`, `replay` | Enregistrement / rejeu des entrées trame par trame + trace mémoire par trame au format UC39.1 (P77 = Whatisit P2) — l'oracle commun de l'échelle N0-N5 | **À ARBITRER** (proposé 2026-11-14) ; après UC37.3 ; critère : deux rejeux = deux traces identiques |
| UC39 | `tracediff`, `recomp`, `transcribe` | Outillage de l'échelle de rétro-ingénierie N0-N5 (P79, `whatisit.md` §9) : UC39.1 format de trace CSV + `tracediff` ; UC39.2 carte champ ↔ adresse (JSON, nomme captures et colonnes, génère les `typedef struct`) ; UC39.3 recompilateur statique N1 (1 instruction = 1 ligne C sur la sémantique de `CPU.c`) ; UC39.4 squelettes N2 (1 routine du CFG UC102B = 1 fonction) ; `scenario` N4 plus tard | **À ARBITRER** (proposé 2026-11-14) ; UC39.1 peut précéder (format adoptable tout de suite par `it.c` de Whatisit) |
| UC101 | all | Démo cible via émulateur ST4Ever (choisie parmi candidats §8.4) : référence visuelle validée + désassemblé complet extrait — **pivot émulation → revival** | démo reconnue + .s extrait |
| UC102A | `analyze` | Moteur d'analyse statique PRG — modules `src/prg.h/c` (header exposé, symtab DRI, reloc bitmap, segmap byte/byte) + `src/prg_analyze.h/c` (runtime detector GFA/PureC/ASM, prologue scanner, trap scanner statique GEMDOS/XBIOS, compiler identifier) + `src/boot_analyze.h/c` (boot sector parser + disasm wrapper) + commande console `analyze <file.prg>` | rapport `analyze` : type/compiler/fonctions/TRAPs sur démo cible |
| UC102B | `analyze --cfg` | CFG statique — `src/prg_cfg.h/c` : basic blocks, arcs BSR/BRA/DBcc/JMP, résolution jump tables SELECT/CASE, détection handlers VBL/HBL installés ($0070) | VBL handler identifié + install vector confirmé sur démo cible |
| UC102C | `annotate` | Annotation sémantique + patterns — `src/prg_annotate.h/c` : listing annotator (labels symtab/TRAP/auto), pattern detector probabiliste (sinus/VBL/blitter/copper-bar/scrolltext) + commande `annotate <file.prg>` → .s commenté dans `use_cases/UC102/` | .s annoté avec patterns ≥ 80% confiance, versionné |
| UC102 | interne | Session collaborative manuelle sur la démo cible (UC101) en exploitant les outils UC102A/B/C : validation et enrichissement humain des annotations automatiques — livrable final : `use_cases/UC102/demo.s` relu et validé par Tonton Marcel | désassemblé .s annoté clos par Tonton Marcel |
| UC103 | interne | Squelette C portable : flot de contrôle + structures de données + HAL stubs (`hal_vbl_wait`, `hal_palette_set`, `hal_ym_write`…) — compile sur PC avec stubs no-op | squelette C compile, aucun crash |
| UC104 | interne | Toolchain cross `arm-none-eabi-gcc` + harness test PC (backend `pi0_pc/` dans Makefile ST4Ever) | démo C tourne sur PC via harness D2D/X11 |
| UC105 | interne | Pi Zero bare metal OS minimal : vecteurs ARM, stack, BSS, UART debug, timer 50 Hz, framebuffer GPU mailbox BCM2835 | écran couleur uni synchronisé VBL sur Pi Zero réel |
| UC106 | interne | Renderer Pi Zero : framebuffer RGB, modes basse/moyenne résolution ST simulés, palette 16 couleurs, sync VBL | rendu visuel HAL vidéo fonctionnel |
| UC107 | interne | Son + inputs bare metal : YM2149 via émulateur AY-3 soft (ARM) + sortie PWM BCM2835, clavier/joystick GPIO ou USB HID minimal | son reconnaissable + inputs actifs |
| UC108 | interne | Intégration complète démo cible sur Pi Zero : code C UC103 + HAL UC105–UC107 + toolchain UC104 | démo comportement reconnaissable sur Pi Zero bare metal |
| UC109 | interne | Backend PC natif D2D/X11 : nouvelle plateforme dans Makefile ST4Ever, réutilise HAL validée sur Pi Zero | démo native sur PC sans émulateur 68k — **objectif revival** |

---

## 7. Propositions d'améliorations

*Claude et Tonton Marcel déposent ici leurs propositions UX/fonctionnelles au fil des UCs. Avant de clore un UC, les propositions sont passées en revue ensemble : celles agréées sont planifiées dans le tableau section 6 et retirées d'ici. **Un UC est clos quand §7 ne contient plus de propositions non arbitrées pour cet UC.***

*Les propositions P1–P5 issues de UC1/UC2 ont été agréées et planifiées (UC4/UC5). Les propositions P6–P8 issues de UC3.1 ont été arbitrées ci-dessous — UC3.1 est donc clos.*

---

### Arbitrage UC1/UC2 (2026-05-30) — *reconstitué depuis UC4/UC5, original non persisté en git*

**P1 — Prompt contextuel toggleable** → **ACCEPTÉ — UC4**

Le prompt affiche l'état courant (trace active, disque monté, fichier sélectionné) en plus du simple `ST4Ever>`. Toggleable pour ne pas encombrer l'affichage.

**P2 — Commande `colors on/off`** → **ACCEPTÉ — UC4**

Activer ou désactiver les couleurs ANSI de la console (utile pour les terminaux sans support VT100 ou pour la redirection vers fichier).

**P3 — Historique persistant `~/.st4ever_history`** → **ACCEPTÉ — UC4**

L'historique des commandes (navigable ↑↓) est sauvegardé entre sessions dans un fichier, comme un shell Unix standard.

**P4 — Mode batch `--script file`** → **ACCEPTÉ — UC4**

Lancer ST4Ever avec un fichier de commandes à exécuter séquentiellement, sans interaction utilisateur. Utile pour les scénarios de test répétables.

**P5 — `make manual` et macro `TEST_MANUAL`** → **ACCEPTÉ — UC4 (R16)**

Séparer les tests automatiques (`make tests`) des tests visuels (`make manual`). La macro `TEST_MANUAL(desc, question)` affiche une question y/n à l'utilisateur pour valider les comportements non automatisables (GUI, rendu). Formalisé en R16.

---

### Arbitrage UC3.1 (2026-05-30)

**P6 — Titre de fenêtre dynamique** → **ACCEPTÉ — R18 + UC3.3**

Chaque vue GUI affiche dans sa barre de titre le contexte courant (`ST4Ever - Dir: C:\demos\`, `ST4Ever - Edit: ENCHANT.PRG [hex]`…). Convention posée en R18 §5, appliquée dès UC3.3 et systématisée dans chaque UC de vue suivant.

**P7 — Mémorisation position/taille des fenêtres** → **ACCEPTÉ — UC5-bis (différé après UC10)**

Architecture conservée : console terminal + vues GUI (voir décision D1 ci-dessous). Module `prefs.c` (fichier INI `%APPDATA%\ST4Ever\prefs.ini`) différé après UC10 : les types de vues edit (hex, txt, disassembly) doivent être stables avant que leurs positions/tailles soient pertinentes à persister. Implémenter `prefs.c` sur une fenêtre `dir` seule serait prématuré — l'API doit couvrir d'emblée tous les types `GUI_WND_*`.

**P8 — Indicateur d'état dans la barre de titre de la console** → **ACCEPTÉ — UC5**

`SetConsoleTitleA` mis à jour à chaque changement d'état (trace, disque monté, fichier sélectionné). Intégré dans UC5 (`where`/`info`) comme effet de bord automatique. Architecture console conservée (voir D1).

**D1 — Décision architecturale : console terminal conservée (2026-05-30)**

P7 et P8 ont soulevé la question : app console (actuelle) vs app GUI multi-fenêtres où la console serait elle-même une fenêtre. Décision : **conserver l'architecture console + vues GUI satellites**. Raisons : (1) transformer la console en fenêtre GUI exigerait un mini-émulateur de terminal (texte scrollable, curseur, input) — travail disproportionné hors objectif Atari ST ; (2) UC4 (line editor) est déjà la bonne UX dans mintty ; (3) `SetConsoleTitleA` (P8) couvre le besoin de statut global sans refonte. L'option "console GUI" reste ouverte comme UC long terme si nécessaire.

---

### Arbitrage UC3.3 (2026-05-31)

**P9 — ESC ferme la vue dir** → **IMPLÉMENTÉ — UC4.1**

`gui_request_close(hWnd)` non-bloquant dans `gui.c` ; ESC dans `dir_handle_key()` ; `gui_close_window()` join conditionnel (thread déjà terminé → retour immédiat). Applicable à toutes les vues futures.

**P10 — Navigation historique dir (pile Précédent/Suivant ALT+←/→)** → **DIFFÉRÉ — UC18**

Coût moyen (`szHistory[N]` + gestion lifetime des nœuds). À réfléchir en contexte `mount` où la navigation dir est directement couplée au drag & drop.

**P11 — Indicateur sélection active dans la vue dir** → **ACCEPTÉ — UC7**

`szLastSelected` dans `dir_view_t`, couleur de fond secondaire (vert sombre) dans `dir_render()`. UC7 est le bon moment : c'est là que la sélection active est consommée par `load`.

**P12 — Flèches ←/→ pour expand/collapse** → **IMPLÉMENTÉ — UC4.1**

LEFT = collapse dir expanded ; RIGHT = expand dir collapsed (lazy-load si besoin). Dans `dir_handle_key()`.

**P13 — ESPACE = sélection pure, sans expand** → **IMPLÉMENTÉ — UC4.1**

ENTER = action (`dir_activate_sel`), ESPACE = `szSelected` mis à jour sans expand/collapse. Séparés dans `dir_handle_key()`.

**P14 — Sélection multiple CTRL+ESPACE/SHIFT+ESPACE** → **DIFFÉRÉ — UC18**

La contrainte "même répertoire uniquement" est raisonnable. Réfléchir en contexte `mount` où la sélection multiple est directement consommée pour le drag & drop multi-fichiers.

**P15 — Masquer fichiers cachés `.*` par défaut** → **IMPLÉMENTÉ — UC4.1**

Filtre `cFileName[0] == '.'` dans `dir_node_load_children(ptNode, bShowHidden)` + option `dir -a` pour tout voir.

**P16 — Focus auto fenêtre dir à l'ouverture** → **IMPLÉMENTÉ — UC4.1**

`SetForegroundWindow()` + `SetFocus()` après `ShowWindow()` dans `win_wnd_thread()`.

**P17 — Recommandation traçabilité 2 phases par UC** → **ACCEPTÉ — R19 §5** *(2026-05-31)*

Formalisé en R19 : Phase 1 (code/tests) + Phase 2 (documentation) obligatoires avant clôture UC. Claude initie Phase 2 sans demande explicite.

**P18 — Version `ST_VERSION` à chaque UCx.y** → **ACCEPTÉ — R20 §5** *(2026-05-31)*

Formalisé en R20 : format `MAJOR.MINOR.PATCH`, mise à jour dans `common.h` en Phase 2 de clôture UC.

**P19 Trace off ne devrait pas clore la console de trace mais seulement filtrer les LOG_TRACE** → **IMPLÉMENTÉ (2026-05-31)**

Avis Claude : ACCEPTÉ — sémantique claire et cohérente : `trace off` = "silence les LOG_TRACE" (filtre), `trace` (no arg) = "toggle la visibilité de la vue" (ouverture/fermeture). Implémenté en 2 fichiers : `src/line.c` (suppression de `trace_close()` + nouveau message utilisateur), `use_cases/use_case_02.c` (ADAPTED markers sur INT-TRC-018/019). `SRTD.md` mis à jour : UFR-CON-031, REQ-TRC-016 ajouté, INT-TRC-012, TC-TRC-015/016. `CLAUDE.md` §6.2 contrat mis à jour.

**P20 TODO(UC3) de trace.h a été oublié** → **ACCEPTÉ — planifié UC4.4**

Avis Claude : ACCEPTÉ — le TODO(UC3.3) dans `trace.c:216` et `trace.h:24` prévoyait de remplacer la sortie stderr par une vraie fenêtre GUI. Oublié pendant UC3.3. Avec l'infra D2D disponible, la vue trace est une fenêtre D2D avec scroll de texte append-only coloré par niveau (plus simple que `dir` — pas d'arbre ni de lazy-load). Mécanisme : `trace.c` poste les entrées via `gui_msg_queue_t` vers le thread fenêtre `GUI_WND_TRACE`. P19 et P20 sont complémentaires : avec P20, la sémantique P19 ("trace off" = filtre, "trace" = toggle vue) gagne encore plus de sens. UC4.4 ajouté au tableau §6.

---

### Arbitrage UC4.1 (2026-05-31)

**P21 — Touche `H` pour toggle hidden files depuis la vue dir** → **ACCEPTÉ — UC5**

Depuis la vue dir ouverte, touche `H` toggle `bShowHidden` + rechargement des enfants du nœud courant + rebuild flat + redraw. Symétrique avec `dir -a` en ligne de commande. Coût : 1 case dans `dir_handle_key()` + appel `dir_node_reload_children()`. Différé de UC4.2 (qui ne touche que le line editor console) à UC5, où `dir_handle_key()` sera de nouveau en scope.

**P22 — F5 pour rafraîchir la vue dir** → **ACCEPTÉ — UC5**

Touche F5 = `dir_node_reload_children(ptView->ptRoot)` + rebuild flat + redraw. Utile dès UC7 quand `load` sera actif et que des fichiers peuvent apparaître/disparaître pendant une session. Coût : 1 case dans `dir_handle_key()`. Différé de UC4.2 à UC5 avec P21 (même scope : `dir_handle_key()`).

**P23 Acceptation de la proposition d'auto-completion**

Lorsqu'il existe plusieurs possibilités d'auto-completion dans les noms de fichiers en argument des commandes, les possibilités s'affichent en color DIM mais sans possibilité de valider l'entièreté de la proposition par Entrée (sans valider la commande), puis un deuxième appui Entrée valide la commande complète.

Avis Claude : **REFUSÉ tel quel — mécanisme TAB standard suffit.** Le double-Enter casse la sémantique fondamentale "Enter = exécuter" (invariant de UC1 à UC4.3). Un premier Enter qui insérerait le ghost sans exécuter surprendrait l'utilisateur habitué à tout shell. L'implémentation UC4.3 est déjà conforme au standard : 1 candidat → insertion immédiate du suffixe par TAB ; N candidats → TAB cycle le ghost DIM ; toute touche non-TAB efface le ghost. Si l'on veut améliorer, la bonne direction est le **préfixe commun** : le premier TAB sur N candidats insère d'abord le plus long préfixe commun aux N candidats (comme bash), puis les TABs suivants cyclent. Cela reste 100 % TAB-driven et ne touche pas Enter.

→ **Proposition reformulée — P23bis (déposée ci-dessous, à arbitrer)**

---

### Arbitrage UC4.3 (2026-06-01)

**P23bis — TAB : insertion du préfixe commun avant le cycle** → **ACCEPTÉ — UC5**

Sur N candidats, le premier TAB insère le plus long préfixe commun dans le buffer ; les TABs suivants cyclent les candidats en ghost DIM. Comportement bash standard.

**P24 — `colors auto` : détection ANSI automatique au démarrage** → **ACCEPTÉ — UC5**

`bColors = isatty(STDOUT_FILENO)` dans `line_init()` : ANSI activé si TTY, désactivé si pipe/fichier. `colors on/off` reste disponible pour forcer.

**P25 — Commande `history [N]` : afficher les N dernières commandes** → **ACCEPTÉ — UC5**

Sans arg : 10 dernières numérotées. Avec arg N : N dernières. Nouvelle `line_cmd_history()` + `CMD_HISTORY`.

**P26 — `trace` (toggle-open) : LOG_TRACE off par défaut** → **ACCEPTÉ — APPLIQUÉ UC4.4**

Avis Claude : ACCEPTÉ — sans ce filtre, chaque `platform_mutex_lock/unlock` dans la boucle de rendu génère une rafale de LOG_TRACE à chaque repaint (vu lors de UC4.4 comme cause du stack overflow). L'utilisateur doit utiliser `trace on` explicitement pour activer LOG_TRACE. Sémantique résultante : `trace` = "ouvre la console pour voir INFO/ERROR/TODO" ; `trace on` = "débogage détaillé avec TRACE". `trace off` inchangé (P19).

---

### Arbitrage UC4.4 (2026-06-01)

**P27 — `trace clear` : vider le ring buffer GUI** → **ACCEPTÉ — IMPLÉMENTÉ UC5**

Avis Claude : ACCEPTÉ, faible coût. Sous-commande `trace clear` : efface le ring buffer `aszLines[]`, remet `iHead/iCount/iScrollOff` à zéro, `gui_invalidate()`. Même scope que `line_cmd_trace()` et `trace_view_t`. UC5 est le bon endroit puisque c'est le dernier UC console/trace.

**P28 — Filtre de niveau minimal dans la vue trace (indépendant du filtre fichier)** → **ACCEPTÉ — IMPLÉMENTÉ UC5**

Avis Claude : ACCEPTÉ — la valeur est réelle : `trace level info` cache les lignes TRACE dans la fenêtre GUI sans les supprimer du fichier log (utile pour voir INFO/ERROR en live sans bruit TRACE). Coût moyen : champ `eMinLevel` dans `trace_view_t` + filtre dans `trace_render()` + cas dans `line_cmd_trace()` (`trace level trace|info|error`). Cohérent avec P26 (TRACE off par défaut). Planifié UC5 pour rester groupé avec les autres améliorations trace/console.

---

### Arbitrage UC5 (2026-06-01)

*Toutes les propositions P21–P28 planifiées pour UC5 ont été implémentées et validées dans ce UC. Aucune proposition UC5 ouverte en §7 — UC5 est clos.*

---

### Arbitrage UC6 (2026-06-01)

*UC6 est un UC purement infrastructure (abstraction fichiers). Aucune proposition UX/fonctionnelle n'a émergé. Aucune proposition §7 en attente — UC6 est clos.*

---

### Arbitrage UC7 (2026-06-01)

**P11 — Indicateur sélection active dans la vue dir** → **IMPLÉMENTÉ — UC7**

P11 était arbitrée ACCEPTÉ depuis UC3.3 et planifiée à UC7. Implémentation conforme :
- `szLastSelected[ST_MAX_PATH]` dans `dir_view_t`, mis à jour sur ENTER et SPACE (fichiers uniquement).
- `g_dir_clrLastSel = {0.04f, 0.28f, 0.10f, 1.0f}` (vert sombre) rendu avant le fond bleu de navigation → les deux couleurs sont visuellement distinctes.

*Aucune autre proposition ouverte pour UC7. Aucune nouvelle proposition UX/fonctionnelle n'a émergé pendant l'implémentation — UC7 est clos.*

---

### Arbitrage UC8 (2026-06-02)

**P29 — Undo (CTRL+Z) dans l'éditeur texte** → **IMPLÉMENTÉ — UC8 (2026-06-02)**

Ring buffer 20 niveaux, snapshot complet + groupage inserts consécutifs. Contrats dans §6.13.

**P30 — Find/Replace (CTRL+F / CTRL+H)** → **DIFFÉRÉ — UC10 ou après**

Avis Claude : ACCEPTÉ. Barre de saisie en bas de fenêtre (style éditeur minimal). À planifier à UC10 quand la famille edit (txt + hex + intégré) est stable.

*Aucune autre proposition ouverte pour UC8. UC8 est clos.*

---

### Arbitrage UC9 (2026-06-02)

**P31 — Undo (CTRL+Z) pour l'éditeur hex** → **DIFFÉRÉ — UC9-bis si besoin**

Avis Claude : ACCEPTÉ différé. Le mode remplacement avec fichiers ATARI ST (< 900 KB) rend l'undo moins critique qu'en texte : l'utilisateur peut re-ouvrir le fichier original. À implémenter si Tonton Marcel en ressent le besoin (même architecture ring-buffer que UC8).

Avis Tonton: OK pour différer UC10, qui va synchroniser les vues => voir comment gérer le CTRL+Z : est-ce pour la vue texte seule ? ou les 2 ? en fonction des modifications cela peut être complexe à gérer (e.g. une modif byte hex, puis une modif text assembleur, que faire en cas de 2 CTRL+Z : normalement appliquer seulement celui de la vue active, mais cela peut ne pas paraître logique à l'utilisateur s'il peut modifier les 2 vues...) ou sinon simplement ne pas implémenter le CTRL+Z dans la vue hex.

**P32 — SHIFT+flèches pour sélectionner une plage**

Utile pour la vue synchronisée assembleur / hex pour visualiser la partie binaire vs code: un surlignage peut apparaître dans les 2 vues lorsqu'un opcode/operand complet est sélectionné et correspond à une instruction assembleur ou vice-versa, une instruction surlignée voit sa correspondance surlignée. Peut-être utile également pour repérer les boucles et conditions dans hex et assembleur, ou encore les structures de données.

Avis Claude : **ACCEPTÉ DIFFÉRÉ — après UC14**. UC10 a posé l'infrastructure de synchronisation hex↔disasm. La sélection par plage prend son plein sens après UC14 (vrai désassembleur avec instructions multi-mots) — sinon toutes les instructions font 2 bytes et la sélection est triviale. Planifier après UC14, soit en UC14-bis, soit intégré dans UC14 si le scope le permet.

**P33 — Commande 'edit hex' pour forcer une ouverture hex d'un fichier**

Permet de visualiser n'importe quel fichier binaire (e.g. memory dump pendant execution UCxx) ou autre, qui ne soit pas par défaut .PRG, .TTP, .TOS. Par contre, la limite de taille reste inchangée, car on reste dans le domaine ATARI ST.

Avis Claude : **ACCEPTÉ — UC10-bis ou intégré dans une UC ultérieure**. Coût faible : `line_cmd_edit()` reconnaît un flag `-h` / `--hex` (`edit -h <file>` ou `edit --hex <file>`) et force `edit_hex_open()` quel que soit le type détecté. Limite EDIT_HEX_MAX_SIZE inchangée. Utile pour ouvrir un dump mémoire ou un `.txt` en hex. À planifier avec P32.

*P32/P33 arbitrées dans UC10 (2026-06-02). UC9 Phase 2 close.*

---

### Arbitrage UC10 (2026-06-02)

*UC10 ajoute le panneau désassembleur synchronisé au hex editor (infrastructure, stub DC.W). P32/P33 issues de UC9 ont été arbitrées ci-dessus. Aucune nouvelle proposition UX/fonctionnelle n'a émergé pendant l'implémentation de UC10 — UC10 est clos.*

---

### Arbitrage UC11 (2026-06-03)

*UC11 est un UC purement interne (décodeur EA + 7 instructions 68000). Aucune proposition UX/fonctionnelle n'a émergé — UC11 est clos.*

---

### Arbitrage UC12 (2026-06-03)

*UC12 est un UC purement interne (arithmétique, logique, multiplication, division). Aucune proposition UX/fonctionnelle n'a émergé — UC12 est clos.*

---

### Arbitrage UC13 (2026-06-03)

*UC13 est un UC purement interne (shifts, rotations, bit ops). Aucune proposition UX/fonctionnelle n'a émergé — UC13 est clos.*

---

### Arbitrage UC14 (2026-06-03)

*UC14 est un UC purement interne (contrôle de flux 68000). Aucune proposition UX/fonctionnelle n'a émergé — UC14 est clos.*

---

### Arbitrage UC15 (2026-06-03)

*UC15 est un UC de validation interne (load .PRG in ST Memory). Aucune proposition UX/fonctionnelle n'a émergé — UC15 est clos.*

---

### Arbitrage UC15A (2026-06-06)

*UC15A est un UC de validation interne (torture test désassembleur). Aucune proposition UX/fonctionnelle n'a émergé — UC15A est clos.*

---

### Arbitrage UC16 (2026-06-04)

*UC16 est un UC purement interne (FAT12 .st image). Aucune proposition UX/fonctionnelle n'a émergé — UC16 est clos.*

---

### Arbitrage UC17 (2026-06-06)

*UC17 est un UC purement interne (codec MSA RLE). Aucune proposition UX/fonctionnelle n'a émergé — UC17 est clos.*

---

### Arbitrage UC18.1 (2026-06-06)

*UC18.1 implémente la vue D2D mount + commandes mount/umount. Propositions ouvertes de §7 déjà planifiées en UC18.2 (P10, P14). Propositions P34–P38 déposées par Tonton Marcel et arbitrées ci-dessous.*

**P34 — Panneau latéral : ajout des propriétés head/sector/tracks modifiables** → **ACCEPTÉ MODIFIÉ — UC18.2**

Les disquettes ATARI ST ont différents formats (head/sectors/tracks) en fonction des démos ou applications, le standard étant 720Ko obtenus par 2 heads / 9 sectors / 80 tracks & 512 BPS. Mais certaines disquettes peuvent augmenter leur capacité par 2 heads / 11 sectors / 82 tracks et être correctement lues par le lecteur de disquette et le WD1772. Le panneau latéral de mount peut offrir le moyen de modifier les paramètres dans la limite du raisonnable (head 1-2, sectors 9-11, tracks 79-82), ces paramètres seront utilisés lors de la sauvegarde image .st / .msa

Avis Claude : ACCEPTÉ MODIFIÉ. Les démos ATARI ST utilisent très rarement les formats non-standard (9 secteurs / 80 pistes est quasi-universel) ; afficher les propriétés BPB en lecture seule couvre 95 % du besoin. **UC18.2 ajoute l'affichage lecture seule** des paramètres BPB dans le panneau propriétés (heads, sectors/track, tracks, BPS — déjà dans `image_st_t`, coût nul) ; **UC20 ajoute la modification** lors de la création d'image.

**P35 — Prévoir une sauvegarde .st / .msa et répertoire en local en option** → **ACCEPTÉ — UC19**

Afin de permettre un reversement .st => répertoire local, la sauvegarde de l'image disquette lors de la commande umount peut se faire par une boite de dialogue avec 3 cases à cocher: l'une génère un fichier disk.st, la deuxième un fichier disk.msa, et la 3ème un répertoire 'disk' avec le contenu identique à la fenêtre 'mount' : par contre, ce répertoire ne peut remplacer le répertoire source utilisé par 'mount' afin de ne pas supprimer de fichier en local. Schéma de principe d'une suppression de fichier dans la disquette:
- ouverture disquette par 'mount' du répertoire sélectionné par 'dir'
- travail sur le contenu de la disquette, par exemple, DEL sur un fichier
- 'umount' ouvre la boite de dialogue ou 'umount --st --msa --dir' génère disk.st, disk.msa et un nouveau répertoire 'disk' dans le répertoire source de 'dir'
- la fenêtre 'mount' est close, le répertoire source est inchangé

Avis Claude : ACCEPTÉ. La boîte de dialogue à 3 cases est le périmètre naturel de UC19 (`umount`). UC18.1 a déjà posé `bDirty` — UC19 exploitera ce flag. L'option `umount --st --msa --dir` sans dialog est pratique pour les scripts. Le répertoire cible `disk/` est toujours créé à côté de la source, jamais en remplacement. Planifié UC19.

**P36 - Première ligne A:\ indique le nombre de fichiers sur 112** → **ACCEPTÉ — UC18.2**

Information " / 112" perturbante dans la première ligne (même s'il s'agit de la limite du nombre de fichier de la root dir, comme indiqué dans le header). Proposition d'intégrer cette information dans le panneau des propriétés - pas besoin que cette propriété soit modifiable, sauf si on veut conserver une cohérence de la gestion des propriétés avec P34.

Avis Claude : ACCEPTÉ. L'info est bien une propriété de disquette mais redondante dans l'en-tête de la liste. UC18.2 : déplacer dans le panneau propriétés ("Root dir capacity: 112 entries") et simplifier l'en-tête à `"A:\\ [SRC]  N files"` sans le `/112`. Si P34 ajoute les propriétés BPB, RDE (Root Directory Entries) y trouve naturellement sa place.

**P37 - Ajouter la propriété modifiable "Bootable Disk" dans mount** → **ACCEPTÉ MODIFIÉ — UC18.2 lecture seule, UC19 écriture**

Permet de rendre le disk bootable (modif bootsector) et/ou de détecter s'il est bootable

Avis Claude : ACCEPTÉ avec découpage. La détection "bootable" sur ATARI ST est plus riche que le seul checksum WD1772 : elle comprend la présence d'un `JMP`/`BRA` en octets[0:1] du bootsector, la somme de contrôle (mots 16-bit big-endian ≡ 0x1234 mod 0x10000), et d'autres indicateurs comme la présence du dossier AUTO sur la FAT. UC18.2 ajoute l'indicateur "Bootable: YES/NO" en lecture seule dans le panneau propriétés (critère checksum WD1772 + JMP/BRA). Des images de test ATARI ST réelles (boot / non-boot) valideront les cas lors de UC18.2. La modification du checksum (rendre bootable) est différée à UC19 avec confirmation utilisateur.

**P38 - Analyse bootsector de l'image disque** → **ACCEPTÉ — UC18.2**

Un raccourci clavier permet d'ouvrir un panneau affichant le contenu du bootsector, en particulier s'il contient du code ou tout autre contenu (e.g. texte, signature, loader, ...). Le panneau peut contenir une vue hexadécimale basée sur celle existante UC9 en accompagnement des infos du panneau. Sans surcharger la solution technique, une fenêtre UC9 peut simplement remplacer le panneau et indiquer les informations clés du bootsector dans le titre de la fenêtre (bootable disk, H2/S9/T80, 720ko -- boot contains code(e.g. medium res code)/loader(e.g. not FAT12 filesystem)/packer(e.g. typical demo packers - Orion Sly Packer)/signature(e.g. text print on boot)/protection(e.g. Rob Northern Copylock, Yoda Lock-O-matic, ...)) ou même indiquer ces messages directement dans la console (Bootsector Infos: ...)

Avis Claude : ACCEPTÉ. Réutiliser `edit_hex_open()` sur les 512 octets du bootsector est la bonne approche — aucun nouveau composant. UC18.2 : raccourci `B` dans `mount_handle_key()` → extrait `aDisk[0..511]` dans un fichier temporaire → `edit_hex_open()`. Le titre de la fenêtre indique les infos clés détectées par une heuristique simple : `"ST4Ever - Edit: bootsector [H2/S9/T80 720Ko — code]"`. Cette détection fait office de **placeholder** : Tonton Marcel proposera un dataset de bootsectors types pour enrichir et calibrer la détection (code/loader/packer/signature/protection) dans un UC ultérieur dédié. La heuristique initiale UC18.2 se limite aux critères les plus discriminants (bootable + JMP/BRA vs BPB vs texte en clair).

---

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P34 (géométrie BPB lecture seule) | ACCEPTÉ MODIFIÉ | UC18.2 |
| P35 (dialog umount save .st/.msa/dir) | ACCEPTÉ | UC19 |
| P36 (supprimer /112 de l'en-tête liste) | ACCEPTÉ | UC18.2 |
| P37 (indicateur Bootable lecture seule) | ACCEPTÉ MODIFIÉ | UC18.2 |
| P38 (analyse bootsector via edit_hex) | ACCEPTÉ | UC18.2 |

*Toutes les propositions P34–P38 ont été arbitrées — UC18.1 est clos.*

---

### Arbitrage UC18.2 (2026-06-06)

**P39 — Status bar dans la vue mount** → **À ARBITRER**

Avis Claude : La vue mount pourrait afficher une barre de statut persistante en bas de fenêtre (1 ligne, fond légèrement différent) indiquant : nombre de fichiers sélectionnés (multi-sel P14), espace libre, et l'état dirty `[*]`. Cela évite de chercher ces informations dans le panneau droit. Coût moyen : `MOUNT_STATUS_H` constante, réduction de `iWndHeight` utilisable dans `mount_render()`. À arbitrer pour UC19 ou laissé comme amélioration cosmétique optionnelle.

**P40 — Barre de progression lors de la copie de gros fichiers dans mount** → **À ARBITRER**

Avis Claude : `mount_view_add_file()` est synchrone et peut bloquer plusieurs secondes pour des fichiers > 500 Ko (limite FAT12). Une `LOG_INFO` de progression par tranche de 64 Ko dans la boucle de lecture + `gui_invalidate` pour afficher "Copying… X%" dans la status bar (P39). Coût faible si P39 est implémenté. Différer à UC19 où le périmètre `add_file` sera de nouveau en scope.

**P41 — Raccourci `Enter` dans mount → ouvrir le fichier sélectionné en hex** → **À ARBITRER**

Avis Claude : ENTER sur une entrée de la liste mount → `edit_hex_open(szEntryPath)` en extrayant d'abord le fichier dans un temp. Coût moyen (même pattern que P38). Alternative : double-clic. Utile pour inspecter un binaire PRG dans l'image sans le démonter. À planifier UC20 ou après.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P39 (status bar mount) | ACCEPTÉ | UC19 |
| P40 (progression copie) | ACCEPTÉ | UC19 |
| P41 (Enter → hex dans mount) | ACCEPTÉ | UC20 |

*Toutes les propositions P39–P41 ont été arbitrées — UC18.2 est clos.*

---

### Arbitrage UC19 (2026-06-07)

*UC19 implémente P35/P39/P40. Propositions P41 et Bootable-write déjà planifiées à UC20. Aucune nouvelle proposition UX/fonctionnelle n'a émergé — UC19 est clos.*

---

### Arbitrage UC20 (2026-06-07)

*UC20 implémente P41 (ENTER → hex), P37-write (F → bootable), et la commande `image`. Aucune nouvelle proposition UX/fonctionnelle n'a émergé — UC20 est clos.*

---

### Arbitrage UC20A (2026-06-07)

**P42 — Commandes batch `st2msa` / `msa2st`** → **ACCEPTÉ — UC20A**

Conversion en lot d'images disque dans un répertoire, en exploitant directement `image_st_load/save` et `image_msa_load/save` (UC16/UC17, déjà validés). Périmètre :
- `st2msa [--dir <path>] [--all] [-r]` : convertit les fichiers `.st` trouvés en `.msa` du même nom dans le même répertoire.
- `msa2st [--dir <path>] [--all] [-r]` : inverse.
- Sans `--dir` : utilise le répertoire courant de `dir` (via `line_get_selected` ou `szCwd`).
- `--all` : traite tous les fichiers du type source trouvés (sans `--all`, ne traite que le fichier sélectionné).
- `-r` : descend récursivement dans les sous-répertoires via `file_list_dir()` en boucle.
- Option `--zip` : **EXCLUE** — hors scope ATARI ST ; un script bash externe gère l'extraction des archives ZIP.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P42 (st2msa / msa2st batch) | ACCEPTÉ (sans --zip) | UC20A |

*Proposition P42 arbitrée — section §7 à jour.*

---

### Arbitrage UC21 (2026-06-07)

*UC21 est un UC purement interne (émulateur CPU 68000). Aucune proposition UX/fonctionnelle n'a émergé — UC21 est clos.*

---

### Arbitrage UC23 (2026-06-08)

**P43 — MOVEM : save/restore registres (manquant pour vrais programmes assembleur)** → **ACCEPTÉ — UC23-bis**

Avis Claude : MOVEM.L (sauvegarde/restauration de listes de registres sur la pile) n'est pas dans le périmètre UC23 mais est nécessaire dès que le désassembleur ou l'émulateur rencontre du code C compilé ou de l'assembleur DEVPAC standard (prologue/épilogue de fonction). Coût moyen (bitmask 16 bits, loop sur 8 Dn + 8 An, modes 4 et 3). Planifié UC23-bis.

**P44 — ADDA.W / SUBA.W : sign-extension word manquante sur address registers** → **ACCEPTÉ — UC23-bis**

Les handlers groupD/group9 gèrent déjà sz=3 → ADDA.L. La forme ADDA.W (sz=2 pour les An) n'est pas encore implémentée. Coût faible (un bloc sz==2 dans groupD/group9 quand iMode==1). Planifié UC23-bis avec MOVEM.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P43 (MOVEM) | ACCEPTÉ | UC23-bis |
| P44 (ADDA.W/SUBA.W) | ACCEPTÉ | UC23-bis |

*Propositions P43/P44 arbitrées — UC23 est clos.*

---

### Propositions UC24B — Hex viewer sémantique (2026-06-08)

**P46 — Coloration sémantique par secteur dans la vue hex_edit** → **À ARBITRER**

Contexte : UC24A dispose maintenant d'un moteur de classification de secteurs
(`sector_classify()`). La vue hex_edit affiche les octets bruts sans aucun repère
sémantique. Proposition : à l'ouverture d'une image disque dans hex_edit, passer
tous les secteurs en revue via `sector_classify()` (une seule passe, résultats
cachés dans un tableau `aeType[iSectorCount]`), puis teinter chaque ligne de 16
octets avec une couleur de fond discrète selon le type de secteur :

| Type UC24A        | Couleur fond (suggestion) |
|-------------------|--------------------------|
| `BOOTSECTOR_*`    | violet foncé             |
| `FAT12`           | bleu foncé               |
| `DIRECTORY_*`     | teal                     |
| `BSS_ZERO`        | gris très foncé          |
| `UNFORMATTED`     | rouge brique sombre      |
| `CODE_DEMO`       | vert foncé               |
| `PROTECTION`      | orange brique            |
| `DATA_*`          | beige/ocre               |

La couleur se superpose discrètement au fond blanc standard — la lisibilité des
octets et de l'ASCII reste prioritaire (alpha ~30-40%). Le calcul est incrémental
(1 classify par secteur de 512 octets = ~5 µs, 1440 secteurs = < 10 ms total).

Avis Claude : **ACCEPTÉ** — coût faible, valeur pédagogique élevée. Un seul nouveau
champ `aeSecType[ST_MSA_MAX_SECTORS]` dans `edit_hex_view_t` + teinte dans la boucle
de rendu `edit_hex_render_row()`. Ne nécessite pas P47/P48. Cible naturelle : **UC24B**.

**P47 — Fichier JSON d'annotation colocalisé avec l'image disque** → **À ARBITRER**

Proposition : un fichier `<basename>.json` colocalisé avec le `.st` (même répertoire,
même nom de base) stocke l'annotation sémantique persistante de l'image. Structure
conforme au modèle `db/seeds/whatisit.json` déjà posé :

```json
{
  "filename": "image.st",
  "sha256": "...",
  "disk_type": "demo|app|tool|unknown",
  "origin": "...",
  "geometry": { "heads": 2, "spt": 9, "tracks": 80 },
  "notes": "...",
  "boot": { "boots_on_real_st": false, "packer_name": "", ... },
  "labeled_sectors": [
    { "lba": 0, "type": "bootsector_noboot", "notes": "..." },
    { "lba": 1, "type": "fat12",            "notes": "..." }
  ],
  "labels": [
    { "lba": 0, "offset": 0,  "name": "bpb_bps",       "desc": "Bytes per sector" },
    { "lba": 0, "offset": 11, "name": "root_dir_start", "desc": "First root dir LBA" }
  ]
}
```

**Correction de la contrainte de répertoire** : la proposition initiale limitait le
JSON au répertoire `use_cases/UC20A/st/`. Avis Claude : cette contrainte est trop
rigide — le JSON doit simplement être colocalisé avec le `.st` (convention
`<basename>.json`), quel que soit le répertoire. Cela fonctionne partout où
`edit_hex_open()` est appelé. Nouveau module `src/image_annot.c` / `image_annot.h`
avec `image_annot_load()` / `image_annot_save()` (JSON text, pas binaire).

Le JSON est optionnel : s'il est absent, hex_edit fonctionne normalement. S'il est
présent, il enrichit la vue. L'utilisateur peut créer/modifier le JSON manuellement
ou via le bandeau (P48).

Avis Claude : **ACCEPTÉ MODIFIÉ** (contrainte répertoire assouplie). Coût moyen
(parser JSON minimaliste à écrire, ou réutiliser un include C99 single-header comme
`jsmn.h` ~400 lignes). Cible naturelle : **UC24B** (base nécessaire pour P48/P49).

**P48 — Bandeau contextuel secteur dans la vue hex_edit** → **À ARBITRER**

Proposition : un panneau de contexte permanent (bandeau horizontal en bas ou colonne
droite de la fenêtre hex_edit) affiche les informations sémantiques du secteur
courant, mis à jour à chaque déplacement du curseur quand le secteur change :

- **Bandeau secteur courant** : numéro LBA, type UC24A (ex : `FAT12`), score,
  notes du JSON si disponible.
- **Bandeau bootsector** (permanent si BPB valide) : champs BPB décodés — BPS, SPC,
  NFAT, TS, SPT, HDS, root dir capacity, FAT1 LBA, FAT2 LBA, root dir LBA,
  first data LBA, total clusters. Ces valeurs permettent de naviguer
  logiquement dans l'image sans calculer les offsets à la main.
- **Champ "notes" éditable** : zone de texte dans le bandeau pour éditer la note du
  secteur courant. CTRL+S sauvegarde dans le JSON (P47). Ainsi l'annotation du JSON
  devient un jeu d'enfant pendant l'analyse.

Le bandeau rend `edit_hex_view_t` plus "IDE d'analyse" que simple visualisateur.
Implémentation : `HEXED_BAND_H` pixels réservés en bas de la fenêtre, rendu par
`edit_hex_render_band()`.

Avis Claude : **ACCEPTÉ** — valeur pédagogique et pratique maximale. Le bandeau BPB
décodé élimine le besoin de calculer `first_data_lba = fat_lba + nfat*spf + 14` à
la main. Dépend de P47 (JSON) pour les notes éditables. Coût moyen. Cible : **UC24B**.

**P49 — Labels cliquables dans le bandeau → navigation par adresse** → **À ARBITRER**

Proposition : les labels définis dans le JSON (champ `"labels"` de P47) s'affichent
dans le bandeau (P48) sous forme de liens cliquables. Cliquer sur un label déplace
le curseur hex à l'adresse correspondante (`lba * 512 + offset`).

Pour le bootsector BPB valide, les labels BPB standard sont générés automatiquement
sans intervention JSON (ex : clic sur "root dir" → jump à `root_dir_lba * 512`) :

| Label auto (BPB valide) | Adresse calculée |
|-------------------------|-----------------|
| `FAT1`                  | `fat1_lba * 512` |
| `FAT2`                  | `fat2_lba * 512` |
| `Root dir`              | `root_dir_lba * 512` |
| `Data cluster 2`        | `data_start_lba * 512` |

Les labels custom du JSON s'ajoutent à la liste auto. Un clic sur une entrée
`labeled_sectors` dans le bandeau saute au début de ce secteur.

Ce mécanisme transforme l'image disque en un document navigable, analogue à un
debugger source-level mais pour le binaire brut d'une disquette.

Avis Claude : **ACCEPTÉ** — coût faible une fois P47/P48 en place (event click →
calcul offset → `edit_hex_set_cursor_pos()`). Cible : **UC24B** (après P47/P48).

| Proposition | Décision provisoire | UC cible proposée |
|-------------|---------------------|-------------------|
| P46 (coloration sémantique secteurs)     | ACCEPTÉ — **IMPLÉMENTÉ UC24B** | ✓ clos |
| P47 (JSON annotation colocalisé)         | ACCEPTÉ — **IMPLÉMENTÉ UC24C** | ✓ clos |
| P48 (bandeau contextuel secteur/BPB)     | ACCEPTÉ — **IMPLÉMENTÉ UC24C** | ✓ clos |
| P49 (labels cliquables → navigation)     | ACCEPTÉ — **IMPLÉMENTÉ UC24D** | ✓ clos |

**Découpage contexte conversation** (décidé 2026-06-08) :
- **UC24B** : P46 seul — ~150 lignes, zéro nouveau module. Conversation légère.
- **UC24C** : P47+P48 couplés — nouveau module `image_annot.c` + rendu bandeau. Conversation moyenne.
- **UC24D** : P49 seul — navigation click, s'appuie sur UC24C validé. Conversation légère.

**Points d'entrée pour démarrage à froid** :
- API classification disponible : `sector_classify()` dans `src/sector_analysis.h`
- Vue hex actuelle : `src/edit_hex.c` / `src/edit_hex.h` — struct `edit_hex_view_t`
- Modèle JSON de référence : `db/seeds/whatisit.json` (format déjà défini et documenté)
- Dépendance UC24B→C→D : séquentielle (chaque UC valide avant le suivant)

*Propositions P46–P49 déposées et découpées, en attente d'arbitrage de Tonton Marcel.*

---

### Arbitrage UC20A post-validation (2026-06-08)

**P45 — Support des formats MSA étendus (spt > 9, tracks > 80)** → **À ARBITRER**

Contexte : `msa2st --all` sur un répertoire de test a révélé que 3 des 4 fichiers MSA
ne se convertissent pas. Analyse header :

| Fichier | spt | tracks | Taille | Résultat |
|---------|-----|--------|--------|----------|
| 7.msa  | 10  | 81     | 829 Ko | REJETÉ   |
| 8.msa  | 10  | 81     | 829 Ko | REJETÉ   |
| 9.msa  | 10  | 82     | 840 Ko | REJETÉ   |
| 10.msa | 9   | 80     | 720 Ko | OK ✓     |

Les 3 fichiers sont des MSA valides en format **étendu ATARI ST** (10 spt × 2 sides ×
81-82 tracks), utilisé par certaines démos et utilitaires exploitant la capacité
maximale du WD1772. ST4Ever ne les supporte pas car `image_st_t` a un buffer fixe
de 737 280 octets (standard DD : 9×2×80×512).

**Correction appliquée (Option A)** : message d'erreur explicite dans
`image_msa_load()` — "extended format not supported spt=10 tracks=81 needs=829440
bytes (max IST_DISK_SIZE=737280)" — à la place de l'ancien "bad geometry" générique.

**Correction complète (Option B)** : rendre `image_st_t` à géométrie variable
(buffer dynamique, champs spt/tracks/sides). Touche `image_st.h/.c`, `image_msa.c`,
et tous les consommateurs. Scope significatif.

Avis Claude : **DIFFÉRÉ**. Si la démo cible UC101 est en format standard (9 spt,
80 tracks — c'est le cas de la quasi-totalité des démos ATARI ST connues), ce UC
n'est pas bloquant avant UC101. Si une démo cible exige le format étendu, activer
l'Option B avant UC101. À confirmer lors du choix de la démo en UC101.

---

### Bugs et évolutions 2026-06-10 — Revue console + 2-SR.md §1.1

*(Tonton Marcel a mis à jour 1-OC.md suite à la revue de 2-SR.md §1.1.)*

#### Bugs corrigés (implémenter immédiatement)

**BUG-01 — `trace level info` émettait un warning parasite** → **CORRIGÉ**

La vérification générique `iArgc > 2` dans `line_cmd_trace()` se déclenchait avant
le branchement `level`, qui prend légitimement un 3ème argument. Fix : exclure
`level` et `clear` de cette garde (les deux branches gèrent déjà leur propre
vérification d'arité).

**BUG-02 — `image --msa` sur un fichier `.st` créait un `.st`** → **CORRIGÉ**

`line_cmd_image()` ignorait les fichiers `.st`/`.msa` sélectionnés et ne proposait
que le Case "open mount" ou "directory→image". Ajout du Case 2 : si la sélection
(ou l'argument) est un fichier `.st` ou `.msa` existant, le charger comme source
et le sauvegarder au format cible (extension remplacée automatiquement).
Comportement : `image --msa path/xx.st` → `path/xx.msa` ; `image --st path/xx.msa`
→ `path/xx.st`. Distinct des commandes `st2msa`/`msa2st` (batch sur répertoire).

**BUG-03 — Noms de fichiers avec espaces non fonctionnels en auto-complétion** → **CORRIGÉ**

Deux problèmes liés :

1. *Parser* (`line_parse_cmd`) : `strtok_r` découpait sur tous les espaces sans
   reconnaître l'échappement `\ `. Remplacé par `line_next_token_unescape()` qui
   traite `\ `, `\(`, `\)` comme des littéraux dans un token.

2. *Auto-complétion TAB* :
   - Le scan de token cherchant `uiTokenStart` ne distinguait pas l'espace unescapé
     (séparateur) de l'espace escapé `\ ` (partie du nom). Corrigé.
   - `line_complete_path_query()` retournait des noms bruts avec espaces, provoquant
     une confusion à l'insertion. Ajout de `line_escape_path()` : les espaces et
     parenthèses sont escapés dans les candidats retournés. Le prefix entrant est
     d'abord unescapé via `line_unescape_path()` pour la comparaison filesystem.
   - Résultat : `load My` + TAB → `load My\ File.prg` (suffixe `\ File.prg`
     inséré, puis unescape dans le parser → argv[1] = `"My File.prg"`).

---

#### Propositions nouvelles — À arbitrer par Tonton Marcel

**P50 — `dir --select <path>` : sélectionner un fichier/répertoire sans GUI** → **À ARBITRER**

Permet de sélectionner directement un fichier ou répertoire depuis la console sans
ouvrir de fenêtre GUI. Utile dans les scripts (`--script`) pour pré-sélectionner une
cible avant un `load`, `mount`, `image`, etc.
`dir --select path/to/file.prg` → équivalent à naviguer et appuyer ESPACE dans la
vue dir, mais en mode headless.

Avis Claude : **ACCEPTÉ** — coût faible : `line_cmd_dir()` détecte `--select`,
appelle `line_set_selected()` directement sans `dir_open()`. Aucun nouveau module.
Très utile pour les tests automatisés via `--script`.

**P51 — Commande `script <file>` depuis une session interactive** → **À ARBITRER**

Actuellement, l'exécution d'un script nécessite de lancer ST4Ever avec
`ST4Ever --script <file>` depuis l'extérieur. P51 ajoute la commande `script
<file>` utilisable depuis une session active, sans quitter l'application.
Comportement : ouvre `<file>`, exécute chaque ligne comme une commande console,
affiche les retours, puis rend la main à l'utilisateur. En cas d'erreur sur une
ligne : log + continue (pas d'arrêt du script).

Avis Claude : **ACCEPTÉ** — `--script` existe déjà dans `line_run_script()` (UC4.3).
La commande `script <file>` réutilise cette fonction directement depuis
`line_cmd_script()`. Coût minimal. Planifier dans le prochain UC console (potentiellement UC5-bis ou UC25-pre).

**P52 — Raccourci CTRL+O pour ouvrir le mount** → **À ARBITRER**

CTRL+M est déjà utilisé (MOVE terminal standard). CTRL+O (`Open`) est libre.
Comportement : CTRL+O dans la console → `mount_open` sur la sélection courante
(même effet que taper `mount` + ENTER).

Avis Claude : **ACCEPTÉ** — même pattern que les autres raccourcis CTRL (CTRL+D→dir,
CTRL+L→load, CTRL+E→edit). Un seul `case CON_KEY_CTRL_O` dans la boucle
`line_read_rich()` → `line_shortcut(ptCtx, szBuf, "mount")`. Coût nul.
Planifiable dès le prochain UC qui touche `line_read_rich()`.

**P53 — Navigation arborescente dans la vue mount (répertoire local + sous-répertoires FAT12)** → **À ARBITRER**

UFR-CON-070 mentionne "from a given directory". Deux problèmes confirmés par Tonton
Marcel le 2026-06-10 :

1. **`mount ./répertoire` incomplet** : `mount_dir_cb()` ligne ~850 ignore
   silencieusement tous les sous-répertoires locaux (`if (bIsDir) return;`).
   Résultat : `mount ./linux` n'affiche que les fichiers situés à la racine du
   répertoire (sous-répertoires absents).

2. **Images `.st` avec sous-répertoires non navigables** : `image_st_list_root()`
   retourne les entrées FAT12 du root dir, y compris les dossiers, mais ceux-ci
   apparaissent comme des fichiers de 0 octet dans la vue mount sans possibilité
   de les ouvrir ou naviguer dedans.

**P53 étendu** — proposition révisée : navigation arborescente dans la vue mount
avec le même principe +/- que la vue `dir` :

*Côté local → image (.st création)* :
- Lors du montage d'un répertoire local, `mount_dir_cb` crée les sous-répertoires
  FAT12 correspondants via `image_st_mkdir()` (à créer) et y place récursivement
  les fichiers enfants. Les noms sont tronqués au format 8.3 ATARI. Alerte si un
  fichier dépasse 512 Ko ou si le nombre total d'entrées FAT12 est insuffisant.

*Côté image .st → navigation* :
- Les entrées de répertoire FAT12 (attr `IST_ATTR_DIR`) dans la liste mount sont
  affichables comme nœuds expansibles. Un clic ou ENTER sur un dossier navigue
  dedans (nouveau `image_st_list_dir(ptImg, szDirPath, ...)` à créer). Un raccourci
  `←`/backspace remonte au niveau parent (chemin courant conservé dans `mount_view_t`).
- Les champs BPB dans le panneau propriétés restent valides (inchangés) ; les
  sous-répertoires n'ont pas de BPB propre.

*État BPB sur montage depuis répertoire local* :
- Les champs BPB standard (head/spt/tracks) sont affichés comme `—` car non définis
  par un bootsector réel. Le reste du panneau (taille, espace libre, dirty) est
  calculé normalement.

Avis Claude : **ACCEPTÉ — coût significatif**. Nécessite `image_st_mkdir()` +
`image_st_list_dir()` dans `image_st.c`, modification `mount_dir_cb()` (récursivité),
et extension `mount_view_t` (chemin courant + pile de navigation). À planifier en
**UC-mount-tree** (nouveau UC après UC24E, avant UC25).

**P54 — `edit --hex <file>` force l'ouverture en hexadécimal** → **À ARBITRER**

Permet d'ouvrir n'importe quel fichier binaire (dump mémoire, `.txt`, etc.) en vue
hex, sans détection automatique du type. Déjà noté P33 (arbitré ACCEPTÉ, cible
UC10-bis). La numérotation P54 est une ré-émergence confirmant la priorité.

Avis Claude : **ACCEPTÉ — DÉJÀ ARBITRÉ sous P33**. Vérifier si implémenté dans UC10.
Si non, reporter en UC25-pre ou UC26-pre. Un flag `-h`/`--hex` dans `line_cmd_edit()`
force `edit_hex_open()` quel que soit le type détecté.

**P55 — Supprimer la commande `umount` : fermeture de la fenêtre mount suffit** → **ACCEPTÉ**

Arbitrage révisé 2026-06-10 (Tonton Marcel) : `mount` dans un script n'a aucun sens
actuellement — il n'existe pas de commande console permettant de manipuler le
contenu d'une image de façon headless (ajout/suppression de fichiers dans l'image).
Dès lors, `umount --st/--msa/--dir` dans un script n'aurait d'intérêt que si le
script pouvait d'abord modifier l'image via mount, ce qui n'est pas le cas.

Avec P56 (`image --dir`), toutes les opérations batch de conversion sont couvertes
sans ouvrir de vue mount :
- Créer image .st/msa depuis répertoire → `image --st mydir/` ou `image --msa mydir/`
- Convertir .st ↔ .msa → `image --msa x.st` / `image --st x.msa`
- Extraire image → répertoire → `image --dir x.st` (P56)

La commande `umount` est donc supprimée. ESC ou WM_CLOSE sur la fenêtre mount
déclenche déjà la boîte de dialogue save (si dirty). La commande `help` est mise à
jour. Le raccourci CTRL+U dans la console est libéré.

Planifié UC24E (même UC que P50/P52/P56 — coût nul : simple suppression de
l'entrée CMD_UMOUNT dans la table des commandes + mise à jour `help`).

**P56 — `image --dir [<folder>] [<path/xx.st|msa>]` : extraire image → répertoire local** → **À ARBITRER**

Complément de la commande `image` pour l'opération inverse : extraire le contenu
d'une image `.st` ou `.msa` dans un répertoire local. Sans argument folder, le
répertoire cible est `./disk` (ou `./disk[N]` si `disk` existe déjà). Exemple :
`image --dir path/xx.st` → crée `./disk/` contenant tous les fichiers de l'image.
`image --dir myfolder path/xx.msa` → crée `myfolder/`.

Avis Claude : **ACCEPTÉ** — `mount_save_image(..., MOUNT_SAVE_DIR, szDstDir)` existe
déjà (UC19). Il suffit d'ajouter le flag `--dir` dans `line_cmd_image()` et de gérer
la numérotation `disk[N]`. Coût faible. Peut s'intégrer dans le même UC que P50/P51
ou dans un UC console dédié.

---

#### Point documentaire (action SR.md)

**DOC — UFR-MNT-010 à reclasser en UFR-CON-075** → **TRAITÉ**

UFR-MNT-010 existait dans l'archivé `SRTD.md` et dans `3 - TC.md`. L'équivalent
fonctionnel UFR-CON-075 est déjà présent dans `2 - SR.md` §1.1 (UC20). La
référence dans `3 - TC.md` (tableau UFR traceability UC20) a été mise à jour de
`UFR-MNT-010` → `UFR-CON-075`. Aucune modification de `use_case_20.c` requise.

| Proposition | Avis Claude | UC cible proposée |
|-------------|-------------|-------------------|
| BUG-01 (trace level warning)       | CORRIGÉ 2026-06-10 | ✓ clos |
| BUG-02 (image --msa .st→.msa)      | CORRIGÉ 2026-06-10 | ✓ clos |
| BUG-03 (espaces auto-complétion)   | CORRIGÉ 2026-06-10 | ✓ clos |
| P50 (dir --select headless)        | IMPLÉMENTÉ UC24E | ✓ clos |
| P51 (commande script interactive)  | IMPLÉMENTÉ UC24E | ✓ clos |
| P52 (CTRL+O → mount)               | IMPLÉMENTÉ UC24E | ✓ clos |
| P53 (navigation arborescente mount)| ACCEPTÉ — coût signif. | UC-mount-tree |
| P54 (edit --hex) = P33             | IMPLÉMENTÉ UC24E | ✓ clos |
| P55 (supprimer umount)             | IMPLÉMENTÉ UC24E | ✓ clos |
| P56 (image --dir extraction)       | IMPLÉMENTÉ UC24E | ✓ clos |
| DOC UFR-MNT-010→UFR-CON-075        | TRAITÉ 2026-06-10 | ✓ clos |

---

### Arbitrage UC24E (2026-06-10)

*Toutes les propositions P50/P51/P52/P54/P55/P56 ont été implémentées et validées
dans UC24E. La proposition P53 (navigation arborescente mount) a été acceptée avec
coût significatif et planifiée en UC-mount-tree. Aucune nouvelle proposition
UX/fonctionnelle n'a émergé pendant l'implémentation — UC24E est clos.*

**P50 — `dir --select <path>` headless** → **IMPLÉMENTÉ — UC24E**

`line_cmd_dir()` détecte `--select`, valide le chemin via `file_stat()`,
appelle `line_set_selected()` directement sans `dir_open()`. Utile dans les
scripts batch pour pré-sélectionner une cible.

**P51 — Commande `script <file>` interactive** → **IMPLÉMENTÉ — UC24E**

`line_exec_script()` (refactorisation de `line_run_script()`) est réutilisée
par `line_cmd_script()`. Alias `r`. En cas d'erreur sur une ligne : LOG_ERROR +
continue (pas d'arrêt). Forward declaration ajoutée pour satisfaire C89.

**P52 — CTRL+O → mount** → **IMPLÉMENTÉ — UC24E**

`CON_KEY_CTRL_O 0x0F` dans `console.h` ; remplace `CON_KEY_CTRL_U` (supprimé
avec P55). Case dans `line_read_rich()` → `line_shortcut(ptCtx, szBuf, "mount")`.

**P54 — `edit -h` / `edit --hex` force hex** → **IMPLÉMENTÉ — UC24E**

Flag `bForceHex` dans `line_cmd_edit()`. Avec `-h`/`--hex`, `edit_hex_open()`
est appelé quel que soit le type détecté par `file_stat()`.

**P55 — Supprimer la commande `umount`** → **IMPLÉMENTÉ — UC24E**

`CMD_UMOUNT` supprimé de `cmd_id_t`, `line_cmd_umount()` (~175 lignes) supprimée,
entrée retirée de `g_line_aCmds[]` et `g_line_aHandlers[]`. ESC / WM_CLOSE
sur la fenêtre mount déclenche déjà la boîte de dialogue save.

**P56 — `image --dir [folder]` extraction image → répertoire** → **IMPLÉMENTÉ — UC24E**

Flag `bExtractDir` dans `line_cmd_image()`. Source : mount view ouverte ou
fichier `.st`/`.msa` en sélection/argument. Répertoire cible : `disk` →
`disk2` … → `disk99` (auto-numérotation). Utilise `mount_view_open()` +
`mount_save_image(MOUNT_SAVE_DIR, szDstDir)`.

---

### Arbitrage UC24F (2026-06-10)

*UC24F implémente P53 (navigation arborescente mount). Les bugs et évolutions
ci-dessous ont émergé lors de la revue UC24E/UC24F — corrections appliquées
2026-06-10, 0 régression.*

#### Bugs corrigés UC24E/UC24F (2026-06-10)

**BUG-04 — `mount ./linux` : seulement 2 fichiers sur 4 visibles** → **CORRIGÉ**

Cause : les fichiers `lx_console.c` et `lx_platform.c` ont un nom de base > 8
caractères (contrainte FAT12 8.3). Ils sont silencieusement ignorés par
`mount_dir_cb()`. Fix : champ `iNotImported` ajouté à `mount_view_t` ; panneau
propriétés affiche `Skipped: N (8.3 limit)` en orange quand N > 0. Même
comportement pour `mount ./use_cases/test` (fichiers `.st`/`.msa` trop grands).

**BUG-05 — Geometry T1440 au lieu de T80** → **CORRIGÉ**

BPB offset 0x13 = `Total Sectors` (1440) et non `Tracks`. Fix : lire comme
`uiTS`, calculer `uiTracks = uiTS / (uiSPT × uiHeads)` = 1440 / 18 = 80.

**BUG-06 — Geometry affiche H2/S9/T1440 sur mount répertoire local** → **CORRIGÉ**

P53 spécifiait `—` pour la géométrie sur montage de répertoire local (pas de
bootsector réel). Fix : lorsque `ptView->eSrc == MOUNT_SRC_DIR`, les lignes
Geometry et Bootable affichent `—` au lieu des valeurs BPB synthétiques.

**BUG-07 — `image --dir path/xx.st` : xx.st traité comme répertoire de sortie** → **CORRIGÉ**

Fix : dans l'analyse des arguments de `--dir`, si le token suivant se termine
en `.st`/`.msa`, il n'est PAS consommé comme `szExtractDst` mais laissé pour
être capturé comme `szOutPath` (source) par la suite du parseur.

**BUG-08 — ESPACE dans vue dir : surlignage vert non immédiat** → **CORRIGÉ**

`bRedraw = ST_TRUE` était absent du handler SPACE simple dans
`dir_handle_key()`. Ajouté — le fond vert (P11 szLastSelected) s'affiche
dès l'appui barre espace, sans attendre le déplacement du curseur.

**BUG-09 — ALT+LEFT ne fonctionne pas entre deux commandes `dir`** → **CORRIGÉ**

Chaque appel `dir` fermait l'ancien view (réinitialisant l'historique) avant
d'ouvrir le nouveau. Fix : dans `line_cmd_dir()`, l'historique du view précédent
est sauvegardé dans les statiques `g_line_aDirNavHist/Head/Count` de `line.c`,
puis restauré dans le nouveau view avec le nouveau chemin ajouté en tête. Ainsi
`dir ./use_cases` → `dir ./linux` → ALT+← revient à `./use_cases`.

---

### Propositions nouvelles UC24F — À arbitrer par Tonton Marcel

**DOC-01 — UFR-CON-099...105 devraient être en section SW requirements** → **À ARBITRER**

UFR-CON-099 (commande `umount` supprimée, donc cette UFR n'a plus de sens
utilisateur) ; UFR-CON-100..102 sont des SW reqs liés à UFR-CON-098 ;
UFR-CON-103..105 sont des SW reqs liés à UFR-CON-070. Ces exigences s'appuient
sur l'architecture logicielle, pas sur des besoins utilisateur visibles.
Avis Claude : **ACCEPTÉ** — action SR.md : supprimer UFR-CON-099 (commande
supprimée), déplacer UFR-CON-100..105 en section 2 SW requirements avec
rationale "design constraint". Traçabilité TC.md + use_cases_24[E|F].c à
mettre à jour. Impact : Phase 2 uniquement, aucune modification de code.

**DOC-02 — §1.5 de "2 - SR.md" : exigences dérivées** → **À ARBITRER**

La section §1.5 contient des exigences d'architecture/design (derived
requirements) sans lien direct avec un UFR. Avis Claude : **ACCEPTÉ** —
créer une section 2.x "Derived Requirements / Design Constraints" avec
rationale "internal abstraction" et traça UFR `—`. Impact : documentation
uniquement.

**P57 — `trace level` incrémental : [all|info|error|todo]** → **À ARBITRER**

Situation actuelle : `error` n'affiche que LOG_ERROR ; `info` affiche
INFO+TODO+ERROR ; `trace` = identique à `info` si LOG_TRACE désactivés par
défaut (P26 — ambigu). Proposition incrémentale :
- `trace level todo` → LOG_TODO uniquement (fonctions stub actives)
- `trace level error` → LOG_ERROR + LOG_TODO (debug : erreurs + rationale stubs)
- `trace level info` → LOG_INFO + LOG_ERROR + LOG_TODO (tout sauf appels fonctions)
- `trace level all` → toutes les traces (remplace `trace level trace`, plus clair)

Avis Claude : **ACCEPTÉ** — sémantique plus claire et incrémentale. `all` est
plus explicite que `trace` pour "afficher les LOG_TRACE". Coût faible :
modification de `line_cmd_trace()` et `trace_view_t.eMinLevel` enum. Cible
naturelle : **UC25-pre** ou regroupé avec un UC console futur.

**P58 — Commande `image` : --in/--out explicites** → **À ARBITRER**

Situation actuelle : `image --msa path/xx.st` est ambigu (xx.st est-il l'entrée
ou la sortie ?). BUG-02 (corrigé) et BUG-07 (corrigé) en découlent. Proposition :
- Disque monté par `mount` = source par défaut (via `info` → Disk Mounted).
- `--in` : supersède la source par défaut (`--in ./my_dir` ou `--in x.st`).
- `--out` : fichier/répertoire de sortie explicite (`--out ./yopla.msa`).
- Sans `--out` : nom par défaut `./disk.st`, `./disk.msa`, ou `./disk/`.
- Exemple complet : `image --in ./mydir --st --out ./yopla.st`.
- Forme sans option : `image --msa` = crée `./disk.msa` depuis la vue montée.
- Toute forme `image --msa path/xx.st` sans `--in`/`--out` → warning et refus.

Avis Claude : **ACCEPTÉ — coût moyen**. Refactorisation complète du parseur de
`line_cmd_image()`. Implique aussi la mise à jour de `help` et des tests UC24E.
Cible : **UC25-pre** ou UC dédié "image-v2".

**P59 — Menus contextuels clic droit dans vue `dir`** → **À ARBITRER**

TODO UC7 et TODO UC18 mentionnent des menus contextuels pour la vue `dir`
(clic droit sur fichier/répertoire : Open, Load, Edit, Mount, Copy, Delete...).
Avis Claude : **ACCEPTÉ DIFFÉRÉ** — coût élevé (nouveau sous-système menu popup
Win32/X11), cohérent avec P14 (sélection multiple) et les opérations mount.
Cible : après UC25 quand les opérations principales (load/edit/mount/execute)
seront toutes stables.

**P60 — Sélection simple et multi-sélection exclusives dans vue `dir`** → **À ARBITRER**

Comportement actuel défectueux : ESPACE sélectionne en vert, CTRL+ESPACE
commence une multi-sélection en violet sans effacer la sélection verte. Le
retour à la sélection simple (ESPACE après multi) ne retire pas les violets.
Proposition : exclusivité stricte — début de multi-sélection annule la
sélection simple (efface szLastSelected et retire le vert) ; retour à la
sélection simple par ESPACE sur une ligne sélectionnée ou ESC. Comportement
analogue à l'explorateur Windows.
Avis Claude : **ACCEPTÉ** — coût faible, cohérence UX importante. Dans
`dir_handle_key()` : au début du premier CTRL+ESPACE, effacer
`szLastSelected` + `gui_invalidate`. Au ESPACE simple quand `iMultiSelCount > 0`,
vider tout le tableau multi-sélection avant de sélectionner la nouvelle entrée.
Cible : **UC25-pre** ou regroupé avec les corrections dir.

| Proposition | Décision Tonton Marcel | UC cible |
|-------------|------------------------|----------|
| DOC-01 (UFR-CON-099..105 → SW reqs)     | ACCEPTÉ — **IMPLÉMENTÉ Phase 2 UC24G** | ✓ clos |
| DOC-02 (§1.5 SR.md → derived reqs)      | ACCEPTÉ — **IMPLÉMENTÉ Phase 2 UC24G** | ✓ clos |
| P57 (trace level all\|info\|error\|todo) | ACCEPTÉ — **IMPLÉMENTÉ UC24G** | ✓ clos |
| P58 (image --in/--out explicites)        | ACCEPTÉ — **IMPLÉMENTÉ UC24G** | ✓ clos |
| P59 (menus contextuels dir clic droit)   | DIFFÉRÉ | après UC25 |
| P60 (sélection simple/multi exclusives)  | ACCEPTÉ — **IMPLÉMENTÉ UC24G** | ✓ clos |

*Toutes les propositions P57/P58/P60 + DOC-01/DOC-02 ont été implémentées et validées dans UC24G. P59 différée. §7 ne contient plus de propositions non arbitrées pour UC24G — UC24G est clos.*

---

### Arbitrage UC25A (2026-06-11)

*UC25A est un UC de moteur d'exécution + vues GUI. Aucune proposition UX/fonctionnelle n'a émergé pendant l'implémentation — UC25A est clos (Phase 1 + Phase 2 effectuées).*

---

### Arbitrage UC25B (2026-06-11)

*UC25B implémente exec_mem.c (vue hex dump RAM) et exec_asm.c (vue désassembleur). Fix exec_open (g_exec_bOpen=TRUE avant les view opens pour que exec_get_state() fonctionne). Aucune proposition UX/fonctionnelle n'a émergé. Phase 2 effectuée : REQ-EXE-029..032 dans SR.md §2.20, TC-EXE-031..051 dans TC.md §5.93, section UC25B dans 6-UC.md, INTENT markers INT-EXE-031..051 dans use_case_25B.c — UC25B est clos (Phase 1 + Phase 2).*

---

### Arbitrage UC26 (2026-06-11)

*UC26 est un UC purement interne (moteur de rendu Shifter). Le module `shifter.h/c` fournit `shifter_render()`, `shifter_palette_to_rgb()` et `shifter_screen_size()` — consommé par exec_screen en UC27. Aucune proposition UX/fonctionnelle n'a émergé — UC26 est clos.*

---

### Arbitrage UC27 (2026-06-11)

*UC27 implémente la vue écran D2D et `renderer_platform_draw_bitmap()`. Décisions techniques notables :*
- *Format pixel : `shifter_render()` sort `0x00RRGGBB` — en mémoire little-endian bytes [B,G,R,0x00]. D2D avec `DXGI_FORMAT_B8G8R8A8_UNORM` + `D2D1_ALPHA_MODE_IGNORE` interprète exactement [B,G,R,ignoré] → couleurs correctes sans conversion.*
- *Interpolation : `D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR` préserve l'aspect pixel art ST (pas de flou).*
- *Scale : aspect-ratio preserving avec black bars (letterbox/pillarbox) lors du resize.*
- *Bitmap créé et détruit chaque PAINT : acceptable pour un émulateur éducatif (D2D coalesce les WM_PAINT).*

*Aucune proposition UX/fonctionnelle n'a émergé — UC27 est clos.*

---

### Arbitrage UC28 (2026-06-12)

*UC28 implémente le dispatcher Line-A. Décisions techniques notables :*
- *Interception directe dans cpu_step (case 0xA → linea_dispatch) plutôt que via mécanisme d'exception RAM : évite d'écrire du code 68000 machine en C, donne le même résultat visible pour les démos, sans TOS ROM.*
- *case 0xF (Line-F) : cpu_raise_exception(CPU_VEC_LINE_F) — les démos n'utilisent pas Line-F ; l'exception cause un HALT si aucun vecteur installé, ce qui est le comportement correct sur ST sans TOS.*
- *LINEA_PARAM_ADDR = 0x0900 : au-dessus de la table des vecteurs ($0000-$03FF) et de la zone système basse, en-dessous de la zone de chargement des PRGs (ST_LOAD_BASE). Aucun conflit avec le code utilisateur.*
- *linea_init() appelé dans exec_open() après cpu_init() pour que la résolution et l'adresse écran soient celles du PRG en cours de chargement — le bloc reflète l'état réel de la machine avant la première instruction.*

**P61 — `linea dispatch` : implémentation PUT_PIXEL / DRAW_LINE pour démos simples** → **À ARBITRER**

Avis Claude : Pour les démos qui dessinent via Line-A (PUT_PIXEL, DRAW_LINE, FILL_RECT), les stubs actuels sont des no-ops. L'implémentation complète de ces fonctions nécessite de connaître les variables Line-A (V_BAS_AD, V_PLANES, coordonnées dans les registres D0-D7) et d'écrire dans la RAM ATARI ST. Coût moyen par fonction (~50 lignes chacune). À arbitrer selon les besoins de la démo cible UC101 — si la démo utilise Line-A pour dessiner, implémenter dans UC29 ; sinon différer à UC101.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P61 (PUT_PIXEL/DRAW_LINE Line-A) | ACCEPTÉ — **IMPLÉMENTÉ UC29** (PUT_PIXEL) | ✓ clos |

*UC28 est clos (Phase 1 + Phase 2 effectuées, P61 arbitrée et intégrée dans UC29).*

---

### Arbitrage UC29 (2026-06-12)

*UC29 implémente XBIOS/GEMDOS minimaux + Line-A PUT_PIXEL. Décisions techniques notables :*
- *Convention registres pour PUT_PIXEL : D0.w=color, D1.w=y, D2.w=x (documentée dans Atari ST Internals). Pas de déréférencement de pointeurs PTSIN/INTIN — simplifie l'implémentation et évite la gestion de deux zones mémoire supplémentaires dans le bloc Line-A.*
- *Bitplane write : pour chaque plan p, lecture du mot courant en RAM (big-endian), set/clear du bit correspondant à la position x, écriture. Supporte les 3 résolutions (low/med/high). Les coordonnées hors-limites sont silencieusement ignorées (clamp).*
- *XBIOS Setpalette route via `st_write_word(0xFF8240 + i*2)` → dispatcher HW dans ST.c → `ptMachine->auPalette[]` mis à jour. Cohérent avec le reste du pipeline (shifter_render lit auPalette[]).*
- *XBIOS Setscreen : physbase=-1 (0xFFFFFFFF) et rez=-1 (0xFFFF) sont les sentinelles "laisser inchangé" standard TOS.*
- *GEMDOS Pterm0/Pterm : `ptCpu->eState = CPU_STATE_STOPPED` — le thread exec détecte cet état et arrête la boucle d'exécution proprement.*

*Aucune proposition §7 ouverte pour UC29 — UC29 est clos (Phase 1 effectuée, Phase 2 à faire).*

---

### Propositions UC30 — À arbitrer par Tonton Marcel (2026-06-12)

**P62 — Désassembler GEN.TTP après UC30A-E et comparer les architectures** → **À ARBITRER**

GEN.TTP est l'assembleur DEVPAC3 d'origine (68000 pur, ~1988). Après avoir implémenté notre propre assembleur en UC30A-E, désassembler GEN.TTP avec UC14 et annoter ses blocs fonctionnels (lexer, symbol table, encodeur EA, moteur 2 passes) pour comparer les architectures. Double valeur :
1. Pédagogie : voir comment un assembleur commercial de l'époque résolvait les mêmes problèmes avec les contraintes 68000 (pas de récursion facile, pas de malloc, dispatch via tables JMP)
2. Patterns UC103 : GEN.TTP annotée est une excellente source de patterns 68000 "sérieux" (structures de données, parsers, dispatching) pour le squelette C du revival
Séquence : UC30A-E d'abord (créer), UC30F ensuite (comparer). Pas de code ST4Ever nouveau — travail d'annotation dans `use_cases/UC30F/`.

Avis Claude : **ACCEPTÉ** — coût faible (réutilise le désassembleur existant), valeur pédagogique élevée. Planifier en **UC30F** dans le tableau §6.

**P63 — TOS ROM : désassemblage/annotation pour patterns UC103** → **À ARBITRER**

Un dump ROM TOS 1.x (256 Ko, adresses 0xFC0000–0xFFFFFF) désassemblé avec UC14 et annoté manuellement révèle les patterns de dispatch TRAP, le handler VBL, les accès HW Shifter/YM2149/MFP — exactement les blocs fonctionnels que UC103 doit reproduire en C portable. Cette étape est documentaire/éducative : on ne modifie pas ST4Ever, on produit un `.s` annoté dans `use_cases/UC103/tos_ref.s`.

Avis Claude : **ACCEPTÉ** — coût faible (désassemblage + annotation collaborative). À planifier entre UC101 et UC103 : UC101 valide le moteur d'émulation sur une démo, puis le TOS annoté enrichit UC102/UC103. Préférence : utiliser **EmuTOS** (open source GPL, même interface TRAP, pas de problème de licence pour un projet éducatif) plutôt qu'un TOS propriétaire Atari/Infogrames.

**P64 — TOS ROM : mapper EmuTOS en 0xFC0000 et exécuter les TRAPs nativement** → **À ARBITRER**

Extension de P63 : charger EmuTOS (binaire ROM ~256 Ko) en mémoire ST à 0xFC0000, supprimer l'interception TRAP #1/#13/#14 dans `cpu_step()`, laisser le vrai code TOS s'exécuter. Avantages : compatibilité TRAP complète sans stubs. Risques : EmuTOS fait lui-même des accès MFP/ACIA/Shifter au démarrage — les stubs actuels peuvent le faire crasher avant la moindre TRAP utilisateur. Implique de compléter les stubs HW manquants (MFP timer, ACIA) avant que l'exécution soit stable.

Avis Claude : **DIFFÉRÉ** — après UC101 (moteur validé sur démo) et P63 (EmuTOS annoté). La complexité des stubs HW est sous-estimée sans avoir testé sur une vraie démo. `tos.c` reste utile même avec EmuTOS : `Pterm0` doit arrêter le thread CPU proprement (la ROM TOS ne peut pas faire `ptCpu->eState = CPU_STATE_STOPPED`).

| Proposition | Décision Tonton Marcel | UC cible |
|-------------|------------------------|----------|
| P62 (GEN.TTP désassemblage + comparaison)  | ACCEPTÉ | UC30F |
| P63 (TOS ROM désassemblage EmuTOS → patterns) | ACCEPTÉ | entre UC101 et UC103 |
| P64 (EmuTOS mappé en ROM → TRAPs natifs)   | DIFFÉRÉ | après UC101 + P63 |

---

### Arbitrage Rev_Eng_Guide.md v1.1 (2026-06-14) — Propositions UC102A/B/C

*Suite à l'audit des hooks ST4Ever réels dans Rev_Eng_Guide.md, 12 phases × 3
niveaux documentées (existant/manquant/commandes console). Écart principal : toute
l'analyse **statique** (sans exécuter le binaire) est absente — phases 3/5/7/9/A et
dimension statique des phases 6 et 8.*

**P65 — UC102A : Moteur d'analyse statique PRG** → **À ARBITRER**

Trois nouveaux modules distincts, commande `analyze <file.prg>` :
- `src/prg.h/c` : header PRG exposé (`prg_hdr_t` avec `uiSymSize`/`uiFlags`/
  `uiAbsFlag` manquants dans `load_state_t`), symtab DRI (`prg_symtab_t`),
  reloc bitmap (`prg_reloc_set_t` consultable par le désassembleur), segmap
  byte-par-byte (`prg_segmap_t` : CODE/DATA/JUMP_TABLE/STRING).
- `src/prg_analyze.h/c` : runtime detector (GFA/PureC/ASM via heuristiques
  Mshrink/A4-global/LINK density), prologue scanner (`prg_scan_prologues()`),
  scanner TRAP statique (`prg_scan_trap_calls()` avec table GEMDOS/XBIOS →
  noms symboliques), compiler identifier (`prg_identify_compiler()`), function
  table complète (`prg_build_functable()` avec nommage auto sub_XXXX/leaf_XXXX).
- `src/boot_analyze.h/c` : `boot_parse_sector()` + `boot_disassemble()` —
  wrapper public sur la logique actuellement enfouie dans `image_st.c`/`mount.c`.

Avis Claude : **ACCEPTÉ** — foundation indispensable pour UC102B/C et UC102
collaboratif. Réutilise massivement l'existant (`disasm_range()`, `sector_features_extract()`).
Coût estimé : ~1150 lignes (400 `prg.c` + 600 `prg_analyze.c` + 150 `boot_analyze.c`).
Cible : **UC102A** (tableau §6 mis à jour).

**P66 — UC102B : CFG statique + détection interruptions** → **À ARBITRER**

Module `src/prg_cfg.h/c` : basic blocks par forward-scan depuis chaque fonction
détectée en UC102A, arcs BSR/BRA/Bcc/DBcc/RTS, résolution des jump tables
SELECT/CASE GFA (`prg_resolve_jump_table()` → marque les DC.W comme non-code dans
`prg_segmap_t`), détection des handlers VBL/HBL installés (MOVE.L #addr,$70.W
et Setexc XBIOS). Commande `analyze --cfg <file.prg>`.

Avis Claude : **ACCEPTÉ** — coût élevé mais séparable de UC102A. Les back-edges
DBcc permettent de détecter FOR/REPEAT/WHILE compilés GFA. La résolution des
jump tables est critique pour ne pas désassembler les DC.W comme des opcodes.
Cible : **UC102B** (tableau §6 mis à jour).

**P67 — UC102C : Annotation sémantique + patterns probabilistes** → **À ARBITRER**

Module `src/prg_annotate.h/c` :
- `prg_annotate_listing()` : enrichit `disasm_result_t[]` avec labels symtab DRI,
  noms TRAP symboliques (Fopen/Vsync/...), noms de fonctions auto-générés.
- `prg_detect_patterns()` : réutilise `sector_features_t` (fSinusProfile,
  fVblInstall, fTimingLoops, fHwImmediate) + validation CFG (entrée sans BSR entrant
  + RTE = VBL handler) → patterns avec scores de confiance.
  Commande `annotate <file.prg>` → .s commenté versionné dans `use_cases/UC102/`.

Avis Claude : **ACCEPTÉ** — c'est exactement le système de scoring UC102 décrit au
§8 de CLAUDE.md, traduit en fonctions ST4Ever. Les patterns (sinus, copper-bar,
blitter loop, scrolltext, palette) ont leurs indicateurs déjà présents dans
`sector_features_t`. Cible : **UC102C** (tableau §6 mis à jour).

| Proposition | Avis Claude | UC cible |
|-------------|-------------|----------|
| P65 (UC102A — analyse statique PRG) | ACCEPTÉ | UC102A |
| P66 (UC102B — CFG statique + IRQ handlers) | ACCEPTÉ | UC102B |
| P67 (UC102C — annotation + patterns) | ACCEPTÉ | UC102C |

*Séquence cible : UC30D/E/F → UC101 → UC102A → UC102B → UC102C → UC102 (session manuelle) → UC103+*

---

### Arbitrage — remarque post-Groupe 3 R25 (2026-07-03)

**P68 — `cpu_fetch_word()` avale l'erreur `st_read_word()` (machine éteinte / bus error non propagé)** → **ACCEPTÉ DIFFÉRÉ — UC31**

Repéré par Tonton Marcel en relisant la restructuration R25 du Groupe 3 (`uc01_test_cpu()`) : `cpu_fetch_word()` (`CPU.c:38`) retourne `st_u16_t`, pas `st_error_t` — si `st_read_word()` échoue (machine éteinte, bus error), l'erreur est journalisée (`LOG_ERROR`) mais **pas remontée** : la fonction retourne `0xFFFFu` comme si c'était un mot lu valide, et `uiPC` avance quand même. Conséquence concrète : `cpu_step()` sur une machine éteinte décode `0xFFFF` comme un opcode Line-F et lève une exception — au lieu de renvoyer proprement `ST_ERROR` avec un message clair.

Question posée : faut-il un pointeur croisé entre `cpu68k_t` et `st_machine_context_t` pour que `CPU.c` puisse vérifier `bPoweredOn` directement ?

Avis Claude : **REFUSÉ** (dans les deux sens — `st_machine_context_t*` dans `cpu68k_t`, ou l'inverse). Aucune fonction `st_read_*()`/`st_write_*()` n'accepte de paramètre de contexte (singleton global pur, seul module du projet fonctionnant ainsi) ; un pointeur croisé créerait une API à deux vitesses pour un bénéfice étroit. Un pointeur `cpu68k_t*` dans `st_machine_context_t` inverserait en plus la dépendance de couche (le bus mémoire n'a pas à connaître le CPU). Il n'existe qu'une seule instance de `g_st_machine_ptCtx` dans tout le projet — aucun besoin réel de généralité multi-instance.

**Correctif recommandé** (différé) : faire retourner `st_error_t` à `cpu_fetch_word()` avec le mot lu en paramètre `[out]`, conformément à la convention déjà établie du projet (§4.4). `cpu_step()` vérifierait ce retour avant de dispatcher et renverrait `ST_ERROR` proprement au lieu du faux Line-F. Portée : 28 sites d'appel dans `CPU.c` (tous les modes d'adressage étendus) — trop large pour être traité en fin de session sans validation dédiée.

**Décision Tonton Marcel** : ne pas interrompre la campagne de tagging R25 en cours (Groupes 4+ de `use_case_01.c`, puis les `use_case_NN.c` suivants) pour ce correctif. Les corrections techniques de ce type sont accumulées et documentées ici au fil des sessions R25, puis traitées ensemble dans **UC31** (nouveau, tableau §6, positionné après UC30G et avant UC101) une fois que tous les groupes de tests existants auront été migrés vers R23/R24/R25. Après UC31, reprise du plan UC à partir d'UC101.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P68 (cpu_fetch_word ne propage pas l'erreur st_read_word) | ACCEPTÉ DIFFÉRÉ | UC31 |

---

### Arbitrage — remarque session use_case_04.c / dir.c (2026-07-17)

**P69 — Plusieurs vues `dir` concurrentes + sélection par-fenêtre (prérequis futur Drag-and-Drop)** → **ACCEPTÉ DIFFÉRÉ — UC31**

Question posée par Tonton Marcel pendant la migration de `use_case_04.c` (R23-R27) : `line_cmd_dir()` ferme systématiquement la vue `dir` précédente (`g_line_ptCtx.ptDirView`, cf. `[LINE]19`) avant d'en ouvrir une nouvelle — deux commandes `dir` consécutives ne peuvent donc jamais laisser deux fenêtres ouvertes en même temps. Cela semble contre-intuitif pour un futur Drag-and-Drop entre deux répertoires affichés côte à côte, ou simplement pour comparer deux dossiers visuellement.

Analyse Claude : chaque `dir_open()` construit une `dir_view_t` totalement indépendante (thread, arbre `dir_node_t`, renderer propres) — ouvrir plusieurs fenêtres `dir` en parallèle n'est pas un problème de sécurité mémoire. `gui_invalidate()` ne fait que repeindre l'arbre déjà en mémoire de la vue concernée (pas de re-scan disque à chaque repaint), donc pas de race entre deux fenêtres sur le même dossier — seulement un risque de péremption visuelle si le contenu disque change sous les pieds d'une vue non rafraîchie (déjà vrai aujourd'hui avec une seule fenêtre face au vrai système de fichiers, pas aggravé par le multi-fenêtres). Les deux vrais points durs identifiés sont :
1. `line_context_t.ptDirView` est un pointeur unique, pas une liste — `line_cmd_dir()` n'a nulle part où ranger une deuxième vue sans évolution de structure (tableau, ou abandon du champ dédié au profit d'une recherche dans `gui_context_t.aptWnd[]` par type `GUI_WND_DIR`, cf. `gui_find_window_by_type()` déjà existant).
2. `szSelected` est un slot unique partagé (`line_set_selected()`/`line_get_selected()`) — ENTER/SPACE dans la fenêtre A et la fenêtre B écrasent la même valeur. Correct pour la sémantique actuelle ("dernière sélection gagne"), mais insuffisant pour un Drag-and-Drop qui doit distinguer la sélection source (fenêtre A) de la fenêtre cible du dépôt (fenêtre B).

Avis Claude : **ACCEPTÉ DIFFÉRÉ** — ne pas modifier le comportement de fermeture systématique de `[LINE]19` maintenant. Construire la plomberie multi-fenêtres/sélection-par-fenêtre sans consommateur concret (le Drag-and-Drop lui-même n'est pas encore planifié) risque de figer la mauvaise forme d'API avant de connaître le vrai besoin. Regroupé avec les autres corrections différées de la campagne R25 : traité dans **UC31**, ou directement dans l'UC qui implémentera le Drag-and-Drop si celui-ci est planifié avant UC31.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P69 (dir multi-fenêtres + sélection par-fenêtre, prérequis Drag-and-Drop) | ACCEPTÉ DIFFÉRÉ | UC31 |

---

### Arbitrage — remarque session use_case_04.c / dir.c (2026-07-18)

**P70 — Trois moyens de désélectionner un fichier/répertoire dans la vue `dir`** → **ACCEPTÉ — IMPLÉMENTÉ immédiatement (UC4, pas différé UC31)**

Question posée par Tonton Marcel en relisant `dir_set_selected()`/`dir.c:1151` pendant la même migration `use_case_04.c` que P69 : il n'existe actuellement qu'un seul moyen de remettre `g_line_ptCtx.szSelected` à vide — démarrer une multi-sélection (CTRL+SPACE efface la sélection simple, P60). Proposition en trois moyens complémentaires :

1. **Existant** : démarrer une multi-sélection (CTRL+SPACE) efface la sélection simple (P60, déjà implémenté).
2. **Nouveau** : appuyer SPACE sur un fichier/répertoire déjà sélectionné (vert) le désélectionne au lieu de re-committer le même chemin (toggle).
3. **Nouveau** : option console `dir --unselect`, headless, pour scripts (`--script`/`script`) — symétrique de `dir --select <path>` (P50/UC24E).

Analyse Claude : contrairement à P69 (même session), ce correctif n'a ni risque architectural (pas de nouvelle structure de données, pas de pointeur unique à faire évoluer en liste) ni périmètre large (P68 touchait 28 sites d'appel) — les trois mécanismes sont indépendants et tiennent chacun en quelques lignes :
- Mécanisme 2 : un seul test `strcmp(ptView->szLastSelected, ptNode->szPath)` ajouté dans la branche SPACE (sans CTRL) de `dir_handle_key()` (`dir.c`, nouveau tag `[DIR]32`), avant l'appel à `dir_commit_file_selection()`.
- Mécanisme 3 : nouveau flag `bUnselectOnly` dans `line_cmd_dir()` (`line.c`, nouveau tag `[LINE]22`), miroir exact du bloc `--select` existant (`[LINE]18`) — `line_set_selected("")` + effacement de `ptDirView->szLastSelected` et `gui_invalidate()` si une vue est déjà ouverte, pour que le vert de la fenêtre reste cohérent avec la console.

Avis Claude : **ACCEPTÉ — implémenté immédiatement** plutôt que différé à UC31. `use_case_04.c` est encore ouvert (Phase 1 en cours, R25) et touche exactement `dir_handle_key()`/`line_cmd_dir()` — l'intégrer maintenant évite une deuxième passe de tagging sur les mêmes fonctions plus tard. Tags source `[DIR]32`/`[LINE]22` ajoutés ; tests `TC-DIR-065` (toggle SPACE, Groupe 4 fenêtre) et `TC-DIR-066` (`dir --unselect`, Groupe 3 dispatch console) ajoutés à `use_case_04.c` selon R25/R26.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P70 (3 moyens de désélection : multi-sel existant + toggle SPACE + `dir --unselect`) | ACCEPTÉ — IMPLÉMENTÉ | ✓ clos (UC4, session 2026-07-18) |

---

**P71 — Rescan disque automatique à l'expansion d'un dossier collapsed (au lieu du cache `bChildrenLoaded` figé jusqu'à F5)** → **ACCEPTÉ DIFFÉRÉ — UC31**

Repéré par Tonton Marcel en relisant `use_case_04.c:843-855` (séquence TC-DIR-064..067) : `dir_node_load_children()` ne rescanne un nœud que la première fois qu'il est exploré (`bChildrenLoaded == ST_FALSE`, `dir.c:1257`) ; une fois chargé, ré-expandre un dossier précédemment collapsed réutilise le cache tel quel, même si son contenu réel a changé sur disque entretemps (ex. suppression d'un fichier pendant que le dossier était collapsed). Seul `F5` (`dir_refresh_tree()`) force un rescan — et uniquement sur les dossiers **actuellement expansés** (`dir_collect_expanded`/`dir_reexpand_path`, `dir.c:499-513`), pas sur un dossier collapsed qu'on va rouvrir. Il faut donc explicitement penser à F5 avant de rouvrir un dossier pour voir son contenu réel.

Analyse Claude : confirmé, c'est bien le lazy-loading (P22/UC5) en cause, pas un bug — le test `use_case_04.c` documente déjà ce comportement exact (F5 sur collapsed → pas de changement visible ; F5 puis expand → contenu à jour). C'est le modèle standard des explorateurs de fichiers (cache + refresh explicite) plutôt qu'un rescan à chaque clic.

Décision Tonton Marcel : le coût d'un rescan systématique à l'expand est acceptable dans le contexte ST4Ever (répertoires/images ATARI ST bornés par la capacité FAT12, donc peu de fichiers) — le seul cas potentiellement coûteux est un répertoire local contenant un grand nombre d'images `.st`/`.msa` à parcourir, cas où l'utilisateur a intérêt à garder ses répertoires `dir` restreints, éventuellement complété plus tard par une fonction de "pre-type" (filtrage par préfixe de nom) plutôt que par une renonciation au rescan auto. **Différé à UC31** — ne pas interrompre la migration de tests en cours (R25) ; l'implémentation et son arbitrage définitif (rescan systématique à l'expand vs. autre mécanisme) seront traités avec les autres correctifs accumulés (P68, P69).

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P71 (rescan auto à l'expand, au lieu du cache figé jusqu'à F5) | ACCEPTÉ DIFFÉRÉ | UC31 |

---

### Arbitrage session use_case_05.c / visibilité API line.c (2026-07-25)

**P72 — Injection de frappes synthétiques dans `console_read_key()`/`line_read_rich()` pour un test boîte noire complet de la boucle console interactive** → **ACCEPTÉ — UC33 dédié**

Contexte : en resserrant la surface publique de `line.c` aux seules fonctions ayant un appelant de production réel (cf. campagne de tagging `[[test-tagging-campaign]]`, groupe A/B/C), `line_history_add()` et `line_complete_cmd_query()`/`line_complete_path_query()` sont devenues `static` — leur seul appelant réel est `line_read_rich()` (boucle d'entrée brute interactive, ENTER/TAB). Contrairement aux fenêtres GUI Win32 où R28 (`win_evt_send_key()`) injecte de vraies frappes via `SendMessageA`/`keybd_event()`, il n'existe aujourd'hui aucune technique équivalente pour injecter des octets synthétiques dans la source que lit `console_read_key()` (pipe stdin mintty ou `ReadConsoleInputA` Win32) depuis le même process de test — ces fonctions sont donc documentées en rationale Catégorie 3 (R24.2) dans `use_case_05.c` plutôt que testées.

Avis Claude : **ACCEPTÉ comme piste, DIFFÉRÉ** — l'investissement (stdin factice redirigé, ou wrapper de test autour de `console_read_key_pipe()`/`console_read_key_win32()`) est significatif pour une couverture ciblée (dédoublonnage/vidage/débordement de l'historique, complétion TAB) déjà correctement documentée et justifiée en rationale. À reconsidérer si une régression future touche spécifiquement `line_read_rich()` et que la seule rationale ne suffit plus à donner confiance.

**Suivi 2026-07-27** (Tonton Marcel) : plutôt que de laisser P72 sans UC cible, planification d'un **UC33** dédié (tableau §6, après UC32/avant UC101) — même logique que R28 (`win_evt_send_key()`) mais côté console : un `console_read_key_inject()`/équivalent testable, activé uniquement en contexte de test (mêmes garde-fous que `bActiveSpies`/`uiEventDelayMs` en R27/R28 — aucun coût en exécution normale). Périmètre exact (stdin factice redirigé vs wrapper autour de `console_read_key_pipe()`/`console_read_key_win32()`) à trancher en Phase 1 de l'UC. Objectif : ré-ouvrir la couverture perdue sur `line_history_add()`, `line_complete_cmd_query()`/`line_complete_path_query()`, `line_build_prompt()`/`line_redraw()`/`line_shortcut()` (actuellement 100% rationale Catégorie 3, cf. campagne LINE Groupes A/B/F) et TAB-completion en général.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P72 (injection frappes synthétiques console_read_key/line_read_rich) | ACCEPTÉ | UC33 |

---

#### Bugs corrigés session use_case_04.c (2026-07-18)

**BUG-11 — `'H'/'h'` (toggle hidden files) collapsait les dossiers ouverts et perdait le focus clavier** → **CORRIGÉ**

Repéré par Tonton Marcel en relisant `use_case_04.c:843-855` (voir P71 ci-dessus pour
le problème connexe de rescan). `dir_handle_key()` appelait directement
`dir_node_reload_children(ptView->ptRoot, ...)` pour le toggle `H`/`h`, au lieu de
`dir_refresh_tree()` (utilisé par F5/P22) qui seul préserve l'état d'expansion via
`dir_collect_expanded()`/`dir_reexpand_path()`. Conséquence : basculer l'affichage
des fichiers cachés refermait silencieusement tous les dossiers ouverts. De plus,
`iSelectedFlat` était forcé à `-2` (sentinelle "rien sélectionné") au lieu d'être
préservé/clampé comme le fait F5, obligeant l'utilisateur à appuyer deux fois sur
flèche bas pour retrouver le focus (`use_case_04.c` contenait un commentaire de
contournement explicite documentant ce symptôme).

Fix (`src/dir.c`, case `'H'`/`'h'` de `dir_handle_key()`) : remplacé l'appel direct
à `dir_node_reload_children()` par `dir_refresh_tree()` (même mécanisme que F5),
et remplacé `iSelectedFlat = -2` par le même clamp que F5
(`if (iSelectedFlat >= iFlatCount) iSelectedFlat = iFlatCount - 1`).
`use_case_04.c` (groupe INT-DIR-022) réécrit pour dérouler le scénario réel :
expand `visible_dir` → `H` → vérifie que `visible_dir` reste expansé (spy D2D
`"[-] visible_dir"`) et que `iSelectedFlat` est inchangé → `h` → même vérification.
Le contournement "deux DOWN" devenu inutile dans le groupe F5 qui suit a été retiré.

**BUG-12 — `dir <path>` répété vers le même chemin empilait un doublon d'historique de navigation à chaque appel** → **CORRIGÉ**

Découvert en creusant l'échec de `TC-DIR-073..075` (ALT+LEFT/RIGHT, groupe
INT-DIR-024) après le fix BUG-11 — confirmé pré-existant sur `main` (reproduit en
`git stash` avant tout changement de cette session). Le mécanisme BUG-09
(`line_cmd_dir()`, `src/line.c` ~1306-1364, sauvegarde/restauration de
`aszNavHistory` autour d'un `dir_close()`/`dir_open()`) ajoutait systématiquement
une nouvelle entrée d'historique à `iNewHead = g_line_iDirNavHistHead + 1`, même
quand le nouveau chemin ouvert est **identique** au dernier chemin de l'historique
restauré (ex. `dir <path>` suivi de `dir -a <path>` sur le même dossier, ou toute
réouverture consécutive sans navigation réelle entre les deux). Résultat :
`iNavHistHead` grossissait à chaque commande `dir`/`dir -a` répétée, y compris
avant que l'utilisateur n'ait pressé la moindre touche ALT+←/→ — dans
`use_case_04.c`, les 3 appels `dir`/`dir -a` des groupes 3 et 4 laissaient
`iNavHistHead == 2` dès l'ouverture du groupe 4, faussant les assertions
`iNavHistHead == 1`/`== 0` des tests ALT+←/→.

Fix (`src/line.c`, bloc `-- [LINE]21. Manage 'dir' navigation history --`) :
avant d'empiler une nouvelle entrée, comparaison de `szNewRoot` (le chemin qu'on
vient d'ouvrir) avec `g_line_aDirNavHist[g_line_iDirNavHistHead]` (la tête de
l'historique restauré) — si identiques, l'historique restauré est simplement
recopié tel quel (`iNavHistHead`/`iNavHistCount` inchangés) au lieu d'empiler un
doublon. Aucun changement de comportement quand le chemin change réellement (le
cas nominal ALT+←/→ testé depuis UC18.2/P10). `make tests` : 0 warning, 0 failure.

**BUG-13 — ESC dans une vue GUI (dir/mount/edit_txt/edit_hex/exec/trace) ne termine jamais la fermeture côté console : pointeur orphelin + fuite mémoire** → **CORRIGÉ**

Repéré par Tonton Marcel en relisant `use_case_04.c:1187-1193` (avant fix) : après
`win_evt_send_key(ptWnd, VK_ESCAPE)` + un `platform_sleep_ms(100)`, les printf de
debug montraient `ptView`/`ptWnd`/`hNative`/`ptRenderer`/`ptD2D` tous encore non-NULL
— alors que le commentaire du test affirmait "ESC kills the dir GUI window". Analyse :
`gui_request_close()` (P9) ne fait que poster `WM_CLOSE` ; `WM_DESTROY` détruit le
HWND natif et positionne `ptWnd->bOpen = ST_FALSE`, `GUI_EVT_CLOSE` ne détruit que le
renderer D2D — rien n'appelle jamais `dir_close()` (qui seul libère l'arbre, l'array
plat, et met `g_line_ptCtx.ptDirView` à `NULL`). Ce `dir_close()` n'était déclenché
que par la console elle-même (relance de `dir`, ou shutdown). Audit étendu : la même
faille existe à l'identique dans `mount.c`, `edit_txt.c`, `edit_hex.c`, `exec_mon.c`/
`exec_cpu.c`/`exec_mem.c`/`exec_asm.c`/`exec_screen.c`, et `trace.c` — les 6 vues GUI
du projet partagent le même défaut structurel : `GUI_EVT_CLOSE` ne détruit que le
renderer, jamais la structure de vue ni le pointeur propriétaire côté console.

Fix — nouveau mécanisme générique de réconciliation (détail architecture : R29) :
`gui_is_window_open()` (nouvel accesseur `gui.h`/`gui.c`) expose `bOpen` ; `line.c`
ajoute `line_reap_closed_views()` (appelée en tête de `line_dispatch()`, donc à
chaque commande console) qui referme proprement `ptDirView`/`ptEditTxtView`/
`ptEditHexView`/`ptMountView` dès qu'elle détecte leur fenêtre auto-fermée ; `trace.c`
et `exec.c` (modules à état singleton, pas de pointeur dans `line_context_t`) exposent
chacun leur propre `<module>_reap_if_closed()` appelée depuis la même réconciliation
centrale. `use_case_04.c` (TC-DIR-088/089) vérifie désormais les deux étapes
séparément : `gui_is_window_open() == FALSE` juste après ESC (fenêtre native détruite
tout de suite), puis `ptLineCtx->ptDirView == NULL` après la commande console
suivante (réconciliation effective). `make tests` : 0 warning, 0 failure (UC00-UC04,
seule plage actuellement migrée — cf. garde temporaire du Makefile §UC_FILES).

| Bug | Décision | Statut |
|-----|----------|--------|
| BUG-11 (H/h collapse + focus loss) | CORRIGÉ | ✓ clos (UC4, session 2026-07-18) |
| BUG-12 (dir doublon historique navigation) | CORRIGÉ | ✓ clos (UC4, session 2026-07-18) |
| BUG-13 (ESC ne termine jamais la fermeture console-side, 6 vues GUI) | CORRIGÉ | ✓ clos (UC4, session 2026-07-20, cf. R29) |

---

### Décision — Renumérotation UC101+ → anciennement UC31+ (2026-07-26)

Constat de Tonton Marcel : la campagne de tagging R25 (migration `use_case_00.c`→
`use_case_NN.c`) et les correctifs techniques accumulés (P68, P69, P71, et le
chantier ci-dessous) font grossir la série UC30nn bien au-delà du périmètre
assembleur/GEN.TTP/annotate.c initial, alors que l'ancien UC31 était censé être le
point de pivot émulation → revival (§8). Pour ne pas continuer à écraser un numéro
de pivot qui bouge à chaque nouvelle dette technique découverte, toute l'ancienne
série UC31–UC39 (et ses sous-UC UC32A/B/C, portant sur la démo/le revival) est
renumérotée **UC101–UC109 (UC102A/B/C)** — appliqué uniformément dans tout
CLAUDE.md (tableau §6, §7, §8, R10), relu intégralement après recherche/remplacement.

Ce décalage libère le numéro **UC31**, qui redevient disponible juste après UC30G.
L'ancien **UC30H** (dette technique R25 accumulée pendant la campagne R25 : voir
P68/P69/P71 plus haut, désormais étiquetés `UC31`) prend ce numéro **UC31** — le
premier disponible, plutôt qu'un saut arbitraire à UC100. Son périmètre est étendu
pendant cette même session pour couvrir l'**Étape 2** de la migration API fichiers
(voir ci-dessous "file.c/dir.c backend split"). Si d'autres correctifs de même
nature s'accumulent avant que UC31 ne soit clos et qu'UC101 ne démarre, ils suivront
la même logique : **UC32, UC33, …** (numéros bruts, séquentiels).

La série **UC30nn (avec suffixe lettre) reste réservée aux évolutions futures de
`annotate.c`** (UC30G a posé le moteur d'annotation `annotate.h/c` — UC30H, UC30I…
pourront être utilisés pour ses prochaines évolutions fonctionnelles) : aucune
collision avec UC31/UC32/UC33… qui, eux, ne concernent plus `annotate.c`
spécifiquement mais l'architecture générale du projet (dette technique, migration
API fichiers, etc.).

**Règle pour les sessions futures** : le pivot démo/revival et sa suite se
nomment désormais "UC101", "UC102A/B/C", "UC103"–"UC109" — ne plus utiliser
"UC31"–"UC39"/"UC32A/B/C" pour les désigner. "UC31" (et "UC32", "UC33"… si
besoin) désigne la dette technique/l'architecture générale accumulée avant UC101.
"UC30H", "UC30I"… (toujours suffixés d'une lettre après UC30G) restent réservés
aux évolutions futures de `annotate.c` uniquement.

---

### Session 2026-07-26 — `file.c`/`dir.c` : séparation portable/backend (Étape 1 de UC31)

Constat de Tonton Marcel : `file.c` n'avait pas la même architecture portable que
`gui.c`/`renderer.c` (wrapper + `xxx_backend.h` + `win/win_xxx.c`) — `file_list_dir()`
utilisait `opendir()`/`readdir()` (émulation POSIX MinGW) pendant que `dir.c` (ligne
179) dupliquait sa propre boucle `FindFirstFileA`/`FindNextFileA` directement,
au lieu d'appeler `file_list_dir()`. Deux implémentations parallèles du même besoin,
jamais réconciliées, et `dir.c` restait Windows-only pour le chargement des enfants
d'un nœud (aucune implémentation Linux, même stub).

**Étape 1 (faite, cette session)** :
- `src/file_backend.h` (nouveau) : interface privée `file_platform_dir_open/next/
  close()` + `file_platform_mkdir()`, même pattern que `gui_backend.h`/
  `renderer_backend.h`.
- `win/win_file.c` (nouveau) : implémentation Win32 (`FindFirstFileA`/
  `FindNextFileA`/`FindClose`, `_mkdir`).
- `src/file.c` : ne contient plus aucun `#ifdef ST_PLATFORM_*` ; délègue au backend.
- `src/dir.c` : le bloc `FindFirstFileA` dupliqué (95 lignes) est remplacé par un
  appel à `file_list_dir()` ; le tri "dossiers avant fichiers" (deux passes) reste
  local à `dir.c` via un accumulateur (`dir_scan_cb`/`dir_scan_ctx_t`) appliqué après
  un scan unique. `dir_node_load_children()` est désormais 100% portable. Tags R24
  `[DIR]9/35/46/48/49` préservés à l'identique (texte de `[DIR]35` mis à jour car
  "Windows two-pass..." n'était plus exact — propagé aux 3 emplacements).
- Validé : `make all` 0 warning, `check_tags.py --module DIR --strict` 0 erreur/0
  alerte (couverture DIR 100% inchangée), `check_tags.py --strict` global toujours
  4 erreurs préexistantes (ST.c/CPU.c/exec.c/gui.c, hors périmètre), UC00/01/03/04/05
  PASS (UC04 a eu un échec isolé au premier run, confirmé flaky par 5 relances
  consécutives PASS + confirmation que la baseline sans ces changements l'a aussi).

**Étape 2 (reste à faire, dans UC31)** : router `line.c`, `trace.c`, `edit_txt.c`,
`annotate.c/.h`, `as.c`, `image_annot.c`, `sector_analyze.c` vers l'API `file.c`
(`file_open/read/write/close/list_dir`) au lieu de leurs `fopen`/`fread`/`opendir`
directs actuels. `linux/lx_file.c` reste à créer si/quand un build Linux réel est
exercé (aucun backend Linux fonctionnel actuellement, cohérent avec l'état des
autres backends `lx_*.c`).

---

### Arbitrage session use_case_07.c / pertinence de `load.c` (2026-07-27)

**P73 — Dissolution de `load.c` : répartir sa logique entre `ST.c`, `tos.c`, `line.c`** → **ACCEPTÉ — UC32 dédié**

Contexte (relevé par Tonton Marcel en relisant `use_case_07.c`) : `load.c` a été créé
en tout début de projet pour simuler la montée en mémoire ATARI ST d'un `.PRG` (header,
sections, fixups DRI) ou de tout autre fichier en mode raw. Contrairement à `gui.c`/
`renderer.c`/`file.c` (wrappers portables avec backend Win/Linux) ou à `edit_*.c`/
`exec_*.c` (vues GUI), `load.c` ne représente ni l'un ni l'autre : c'est un pont
temporaire entre le filesystem PC et la mémoire ST émulée (`ST.c`). Ce rôle de pont
est de plus en plus redondant avec ce que `tos.c` (TRAPs GEMDOS/XBIOS, créé plus
récemment) et `exec.c` sont en train de couvrir : `line_cmd_execute()` appelle déjà
`load_file()` en interne avant `exec_open()` — `load` n'est donc déjà plus un
préalable indépendant du point de vue utilisateur pour `execute`, seulement un appel
caché. Sur une version plus élaborée de ST4Ever, l'exécution automatique d'un
`.PRG`/`.TTP` logé dans un dossier `AUTO` d'une image vue par `mount` devra de toute
façon déclencher ce chargement sans passer par la commande `load` — exactement le
rôle que jouerait un GEMDOS `Pexec` réel.

Avis Claude : **ACCEPTÉ**. Répartition envisagée (à affiner en Phase 1 de l'UC dédié,
pas figée ici) :
- **`ST.c`** (ou un loader dédié étroitement couplé, appelé directement par
  `exec_open()`) : parsing du header PRG, application des fixups DRI, placement en
  RAM via `st_get_ram_pointer()` — c'est de la logique "machine ST + mémoire", pas de
  la logique de commande console.
- **`tos.c`** : la sémantique "charger puis exécuter" façon GEMDOS `Pexec`, pour que
  `execute` (et plus tard l'auto-run `AUTO/`) déclenche le chargement implicitement,
  sans commande `load` séparée.
- **`line.c`** : ce qui reste de glue commande/messages utilisateur (détection de type
  via `file_stat()`, messages d'erreur "use mount", etc.).

Objectif final : `load.c` disparaît en tant que module autonome (ou se réduit à un
détail d'implémentation interne non exposé), et la commande console `load` disparaît
à terme au profit de `execute` qui charge implicitement. Contrairement aux corrections
ponctuelles accumulées dans **UC31**, ce sujet touche la structure même de plusieurs
modules (signatures `load_file()`/`load_get_context()`/`exec_open()`, tout le
périmètre `line_cmd_load()`/`line_cmd_execute()`) et mérite sa propre Phase 1
(découpage, analyse de complexité) plutôt que d'être noyé dans la liste de correctifs
UC31 — d'où **UC32** dédié (tableau §6), positionné après UC31 et avant UC101.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P73 (dissolution load.c → ST.c/tos.c/line.c) | ACCEPTÉ | UC32 |

---

### Arbitrage session use_case_08.c / edit_txt.c (2026-07-27) — campagne de tagging R23-R28, module EDIT_TXT

Migration complète de `use_case_08.c` (UC8, `edit_txt.c`) vers la stratégie R23-R28 :
138 tags `[EDIT_TXT]N` posés, `check_tags.py --module EDIT_TXT --strict` → 0 erreur,
96% couverture (109 testés + 25 rationale = 134/139 ; 5 tags restent `MISSING` — guards
malloc/realloc/gui_open_window sans hook d'injection de faute, même classe que les
autres modules). `check_tags.py --strict` global toujours limité aux 4 erreurs
préexistantes (ST.c/CPU.c/EXEC.c/GUI.c). `make tests` (UC00-08) et deux relances
consécutives de `test/use_case_08.exe` : 0 warning/0 failure. Nouvelle fonction
`win_evt_send_shift_key()` ajoutée à `win_gui.c`/`win.h` (`[EVT]8`), même pattern que
`win_evt_send_ctrl_key()`/`win_evt_send_alt_key()` (R28) — nécessaire car aucun module
précédent du projet n'avait encore eu besoin d'injecter un vrai chord SHIFT+touche.

**BUG-14 — `etxt_load()` n'exploitait jamais `file_stat()->bExists` : ouvrir un fichier
inexistant "réussissait" silencieusement comme un fichier vide** → **CORRIGÉ**

Découvert en écrivant `TC-EDT-005/006` (robustesse `edit_txt_open()` sur un chemin
inexistant) : `file.h`/`file.c` documente explicitement que `file_stat()` retourne
`ST_NO_ERROR` avec `bExists == ST_FALSE` pour un chemin absent (ce n'est pas une
erreur — `[FILE]7`, établi lors de la campagne FILE) ; `file_stat()` ne retourne
`ST_ERROR` que sur paramètre `NULL`. `etxt_load()` ne testait que
`file_stat(...) != ST_NO_ERROR`, jamais `tStat.bExists` — un chemin inexistant
retombait donc dans la branche `uiBufSz == 0` (mémoire non initialisée par `memset`)
et `edit_txt_open()` "ouvrait" une fenêtre d'édition vide sur un fichier fantôme (log
`TRACE_LOGFILE` confirmé : `edit_txt opened 'use_cases/UC08/no_such_file.txt' (1
lines)`). Un CTRL+S ultérieur aurait alors créé ce fichier de toutes pièces. Fix :
nouveau tag `[EDIT_TXT]139` — garde explicite `if (tStat.bExists == ST_FALSE) { ...
goto done; }` juste après le guard `file_stat()` existant (`[EDIT_TXT]15`, désormais
inatteignable en pratique puisque `file_stat()` ne renvoie `ST_ERROR` que sur `NULL`
et `etxt_load()` ne l'appelle jamais ainsi — classé en rationale Catégorie 3).

**P74 — Première `WM_PAINT` d'une vue GUI : `ptV->hWnd` encore `NULL` au moment de
l'appel, le premier `gui_set_title()` échoue silencieusement** → **ACCEPTÉ DIFFÉRÉ —
UC31**

Découvert en écrivant `TC-EDT-039` (titre de fenêtre après ouverture) : le tout premier
`GUI_EVT_PAINT` d'une fenêtre `edit_txt` (et potentiellement toute vue du projet suivant
le même schéma `gui.c`/`win_gui.c`) peut être dispatché — via `ShowWindow()`/
`CreateWindowEx()`, qui semblent le déclencher de façon synchrone dans certains cas —
*avant* que `gui_open_window()` n'ait fini d'assigner `*phWnd`/`ptV->hWnd` côté appelant.
`etxt_update_title()` lit alors `ptV->hWnd == NULL` et `gui_set_title()` retourne
`ST_ERROR` sans effet (pas de crash — juste un titre resté à la valeur initiale
`tDesc.szTitle` jusqu'au prochain repaint). Confirmé par instrumentation directe
(`fprintf` temporaire dans `etxt_update_title()`) : chaque fenêtre ouverte puis fermée
rapidement (Groupes 1-3, sans attente) n'a jamais eu de second repaint pour corriger le
titre. Le test a été adapté (`TC-EDT-039` vérifie le titre après au moins une touche
gérée, pas immédiatement après l'ouverture) plutôt que de "corriger" le test pour
cacher le symptôme. Avis Claude : **ACCEPTÉ DIFFÉRÉ** — la faille est bénigne (aucune
vue du projet ne dépend aujourd'hui d'un titre correct dès la toute première peinture)
mais touche potentiellement `gui.c`/`gui_open_window()` de façon transversale (toutes
les vues, pas seulement `edit_txt`) ; corriger proprement demande d'étudier si
`*phWnd` peut être assigné *avant* que le thread fenêtre n'entre dans sa boucle de
messages (ou de rendre `gui_set_title()`/le premier `PAINT` tolérants à un `hWnd`
pas encore prêt). Regroupé avec les autres correctifs transversaux de **UC31**.

**Limitation d'environnement confirmée, non liée au code** : lors de cette session,
les tests dépendant d'un vrai chord CTRL/SHIFT (`win_evt_send_ctrl_key()`/
`win_evt_send_shift_key()`, R28) ont échoué de façon intermittente — `GetKeyState()`
ne voyait pas l'état synthétisé par `keybd_event()` dans le thread de la fenêtre
cible. Reproduit à l'identique sur `use_case_04.c` (DIR, déjà établi et validé dans une
session antérieure) : 12 échecs CTRL+SPACE/ALT+LEFT/RIGHT lors d'une relance, puis 0
échec lors des relances suivantes — confirmé comme la même classe de flakiness déjà
documentée dans la mémoire de campagne ("known CTRL+SPACE flake"), pas une régression
introduite par cette session. Deux relances consécutives complètes de
`test/use_case_08.exe` après stabilisation : 0 warning/0 failure.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P74 (première WM_PAINT : ptV->hWnd encore NULL, titre pas mis à jour) | ACCEPTÉ DIFFÉRÉ | UC31 |

---

### Suivi immédiat (2026-07-27, même jour) — nouveau check `[14]` de `check_tags.py`

Tonton Marcel a relu `use_case_08.c` et repéré, à l'œil, une variante du défaut
déjà documenté lors du suivi FILE (checks `[12]`/`[13]`, section précédente) :
plusieurs tags `[EDIT_TXT]N` étaient placés **après** le bloc `INTENT[...]` de
la scène qu'ils documentaient (juste avant les `UC_TEST`/appels réels), au lieu
d'être groupés **avant** ce même bloc `INTENT[...]` — la convention R24/R25 exige
que tous les tags d'une scène précèdent son unique `INTENT[...]`, jamais
l'inverse. Symptôme concret côté algorithme (`check[3]`'s pending-tag flush,
inchangé) : un tag ainsi mal placé se retrouve silencieusement attribué au
**prochain** `INTENT[...]` déclaré plus loin dans la fonction, pas à celui
juste au-dessus de lui.

**Pourquoi les checks `[12]`/`[13]` existants ne l'ont pas détecté** : `[13]`
ne repère que les cas où une citation explicite `(INT-xxx-NNN)` apparaît en
ligne entre le tag et l'`INTENT[...]` qui le récupère à tort — or la quasi-
totalité des `UC_TEST`/`UC_CHECK` du projet ne cite qu'un id `(TC-xxx-NNN)`,
jamais l'id `INT-` lui-même (citation optionnelle, réservée aux `UC_CHECK`
préliminaires). Sans citation `INT-` à comparer, `[13]` ne voit rien à signaler.

**Nouveau check `[14]`** (`check14_tag_after_prior_scenario_citation()`,
`tools/check_tags.py`) : généralise `[13]` en comparant plutôt les citations
`(TC-xxx-NNN)` (quasi systématiques) à la plage `TC-xxx-N...M` déclarée par
chaque `INTENT[...]` (via `parse_tc_chain_refs()`, déjà utilisé par le rapport
de couverture `[6]`). Si un tag se retrouve, dans l'ordre physique du fichier,
après la citation d'un TC appartenant à un `INTENT[...]` **antérieur**, mais
avant le prochain `INTENT[...]` qui va le réclamer, il est signalé — même sans
aucune citation `INT-` explicite. Informationnel (n'affecte pas `--strict`),
même statut que `[12]`/`[13]`. Docstring d'en-tête mis à jour ("14 checks" →
"15 checks"), ligne `SUMMARY` étendue avec `%d stale TC citation(s) [14]`.

**Corrections appliquées dans `use_case_08.c` suite à ce nouveau check** :
6 tags mal placés corrigés (`[EDIT_TXT]1/2/136` groupés avant `INT-EDT-003`,
fusion de `INT-EDT-004`/`TC-EDT-015` dans `INT-EDT-003` — reprendre `edit_txt_open()`
après fermeture n'exerçait aucun tag distinct des tags déjà couverts par
`INT-EDT-003` ; `[EDIT_TXT]49/64` et `[EVT]1/5` groupés avant `INT-EDT-017` ;
`[SPY]13` avant `INT-EDT-016` ; `[EVT]8` avant `INT-EDT-042` ; `[EVT]3` avant
`INT-EDT-022` ; `[EVT]2` avant `INT-EDT-043`). Le bloc de vérification du titre
de fenêtre (`INT-EDT-041`, P74) a aussi été déplacé : il était imbriqué **au
milieu** de la séquence de touches d'`INT-EDT-017` (DOWN/UP puis
END/HOME/CTRL+END/CTRL+HOME), ce qui cassait la contiguïté de la plage
`TC-EDT-040...045` — déplacé après la fin complète d'`INT-EDT-017`, avant
`INT-EDT-018` (PAGE_UP/PAGE_DOWN).

**Passif restant, hors périmètre de cette session** : le check `[14]` global
(`check_tags.py --strict`, sans `--module`) retrouve 9 occurrences pré-
existantes de ce même défaut dans des fichiers déjà migrés et clos
(`use_case_02.c` ×4, `use_case_04.c` ×1, `use_case_05.c` ×3, `use_case_07.c`
×1) — laissées telles quelles pour la prochaine session qui retouchera
chacun de ces fichiers, même traitement que les trouvailles rétroactives de
`[12]`/`[13]` lors du suivi FILE.

---

### Session 2026-07-29 — `edit_hex.c` : bug visuel de troncature du dernier
octet dans la vue hex (BUG-15), corrigé le jour même

**BUG-15 — Dernier(s) octet(s) d'une ligne hex invisibles + curseur qui dérive
vers la droite au fur et à mesure des flèches DROITE/FIN** → **CORRIGÉ**

Contexte : Tonton Marcel soupçonnait, en relisant `use_case_09.c` fraîchement
migré vers R23-R28, un défaut visuel dans la vue `edit hex` (UC9/UC10) : les
derniers octets d'une ligne de 16 octets ne sont pas visibles à l'écran, et le
curseur semble légèrement décalé de plus en plus vers la droite au fur et à
mesure des appuis sur DROITE/FIN. Plutôt que de lire directement `edit_hex.c`,
il a utilisé la traçabilité `INT-HEX-NNN`/`TC-HEX-NNN` de `use_case_09.c`
(campagne R23-R28) pour naviguer vers les tests concernés et demander des
vérifications supplémentaires — confirmant au passage que les spies D2D (R27)
et la traçabilité de test sont directement exploitables pour investiguer un
bug purement visuel sans toucher au code source.

**Root cause** : `renderer_platform_get_font_metrics()` (`win_D2D.c`) retourne
la largeur de cellule mono-espace en la tronquant en `int`
(`(int)ptD2D->fMonoCellW`). `edit_hex.c` (`ehex_render()`) utilisait cet
`iCellW` tronqué pour deux calculs sensibles :
1. La largeur de la boîte passée à `renderer_draw_text()` pour la ligne hex
   complète (`EDIT_HEX_HEX_CHARS * iCellW`, soit 49 colonnes) — or cette boîte
   est dessinée avec `D2D1_DRAW_TEXT_OPTIONS_CLIP` (comportement documenté de
   `renderer_draw_text()`, `renderer.h`), et DirectWrite (mode
   `DWRITE_MEASURING_MODE_NATURAL`) calcule lui-même la largeur réelle
   nécessaire à partir de la métrique **fractionnaire** exacte de la police —
   toujours ≥ la boîte tronquée. Mesuré en conditions réelles : `fMonoCellW
   = 7.1475`, `iCellW = 7` → déficit de 7.23 px sur 49 colonnes, soit **plus
   d'un caractère complet** silencieusement coupé par CLIP.
2. La position de l'incrustation curseur (surbrillance nibble courant),
   calculée indépendamment via `iHexX + iPos*iCellW` (une seule case, son
   propre appel `DrawText`/`FillRectangle`) — alors que la ligne hex complète
   est dessinée en un seul appel continu, positionné par DirectWrite selon
   l'avance réelle (fractionnaire) de la police. L'erreur de position croît
   avec la colonne : 0.44 px à la colonne 1, 6.93 px à la colonne 15 (dernier
   octet de la ligne) — measuré via `use_case_09.c` (`TC-HEX-117..130`,
   nouveaux tests ajoutés pendant cette investigation).

**Fix** : nouvelle fonction portable `renderer_get_font_metrics_f()`
(`renderer.h`/`renderer.c`, tags `[RND]22-23`) + son pendant plateforme
`renderer_platform_get_font_metrics_f()` (`renderer_backend.h`/`win_D2D.c`),
miroir exact de la fonction `int` existante mais sans troncature — ajoutée en
tant que fonction **additive** (aucune signature existante modifiée, donc
aucun des 9 autres modules consommateurs de `renderer_get_font_metrics()`
n'est touché). `edit_hex_view_t` gagne deux champs `fCellW`/`fCellH`
(`edit_hex.h`), peuplés dans `ehex_event_callback()` (`GUI_EVT_PAINT`) juste
après l'appel `int` existant. `ehex_render()` et `ehex_disasm_render()`
utilisent désormais `fCellW` pour : la largeur de la boîte CLIP de la ligne
hex, la largeur du panneau désassembleur (même risque, même corrigé par
prudence), et la position + largeur de l'incrustation curseur HEX/ASCII.
Les anchors de colonnes (`iHexX`/`iAsciiX`/`iDisasmX`) et le hit-test souris
restent en `int` — non affectés (ce sont des ancres arbitraires
auto-cohérentes, pas des largeurs de boîte `CLIP`).

**Validation** : `use_case_09.c` étendu avec `TC-HEX-117..130` (13 nouveaux
tests, tags `INT-HEX-011/013/014` étendus par plage `TC-HEX-NNN..MMM/TC-HEX-
PPP..QQQ` — R23/R14 : plusieurs plages pour un même INTENT) : ligne hex
complète (0x00-0x0F) visible dans le spy `DrawText`, déficit de boîte CLIP
ramené à 0.00 px, dérive du curseur ramenée sous 0.05 px à la colonne 15
(mesurée contre `iHexX + iPos*fMonoCellW`, la position réelle DirectWrite).
`use_case_03.c` étendu avec `TC-RND-083..088` (garde `NULL` sur la nouvelle
fonction, même profondeur que le test existant de sa jumelle `int`).
`make tests` : 0 warning / 0 failure. `check_tags.py --strict` (global et
`--module RND`/`--module EDIT_HEX`) : toujours 4 erreurs pré-existantes hors
périmètre (ST.c/CPU.c/exec.c/gui.c), 0 nouvelle erreur.

**Portée non traitée** : le même risque (boîte `CLIP` dimensionnée depuis un
`iCellW` tronqué, pour du texte multi-caractères) existe potentiellement dans
tout autre module consommant `RENDERER_FONT_MONO` pour des lignes longues —
`dir.c`, `edit_txt.c`, `mount.c`, `exec_asm.c`, `exec_mem.c`, `exec_cpu.c`,
`exec_mon.c`. Non auditée ni corrigée ici (hors périmètre de cette session,
`edit_hex.c` étant le seul module explicitement signalé) ; `R30` ci-dessous
documente le principe pour qu'un futur audit/refactor de ces modules sache
appliquer le même correctif s'il constate le même symptôme.

**R30 — Boîte `CLIP` multi-caractères : utiliser `renderer_get_font_metrics_f()`,
pas `renderer_get_font_metrics()`, dès que le texte dépasse quelques
caractères** *(établie 2026-07-29, BUG-15)*

`renderer_draw_text()` dessine toujours avec `D2D1_DRAW_TEXT_OPTIONS_CLIP`
(contrat documenté dans `renderer.h`). Pour une boîte de largeur `N * iCellW`
(int tronqué), le déficit accumulé par rapport à la largeur réelle nécessaire
(`N * fMonoCellW`) croît avec `N` — au-delà d'un certain nombre de colonnes
(dépend de la police/DPI ; mesuré ≈ 1 caractère complet pour N=49 sur ce
poste), CLIP coupe silencieusement la fin du texte. Toute vue qui dessine une
chaîne mono-espace de plus de quelques caractères dans une boîte dont la
largeur est calculée à partir d'`iCellW` — et *a fortiori* toute incrustation
(curseur, surbrillance) positionnée indépendamment d'une ligne de texte
continue — doit utiliser `renderer_get_font_metrics_f()` (`fCellW`/`fCellH`,
précision fractionnaire) pour ce calcul de largeur/position, et réserver
`renderer_get_font_metrics()` (`iCellW`/`iCellH`, tronqué) aux calculs où une
imprécision de rendu de moins d'une cellule est sans conséquence visuelle
(hit-test souris, hauteur de ligne, ancres de colonnes auto-cohérentes).

**P75 — Auditer `dir.c`/`edit_txt.c`/`mount.c`/`exec_asm.c`/`exec_mem.c`/
`exec_cpu.c`/`exec_mon.c` pour le même risque de troncature CLIP (R30)** →
**À ARBITRER**

Question posée par Tonton Marcel le jour même (2026-07-29) : `R30` documente
le principe pour de futurs développements, mais ne fait qu'espérer qu'un
développeur (humain ou Claude) s'en souvienne en retouchant l'un de ces 7
modules — cela ne garantit pas que le même bug visuel (ou sa variante moins
grave, la simple dérive de position) soit réellement corrigé ailleurs. Faut-il
rattacher cet audit à **UC31** (dette technique déjà en cours,
`fopen`/`opendir` Étape 2 en cours dans le même UC) ou à un nouveau numéro ?

Avis Claude : **ACCEPTÉ — rattaché à UC31, pas de nouveau numéro**. UC31 est
déjà le panier générique "corrections techniques accumulées, traitées avant
UC101" (P68 `cpu_fetch_word`, P69 dir multi-fenêtres, P71 rescan-on-expand,
Étape 2 migration `file.c`) — ce correctif est de même nature (mécanique,
borné, découvert en marge d'une session de test, sans impact fonctionnel
nouveau) et ne justifie pas un numéro dédié. Périmètre attendu pour l'audit,
module par module : (1) le module dessine-t-il une chaîne mono-espace de plus
de ~15-20 caractères dans une boîte `renderer_rect_t` dont la largeur dérive
d'`iCellW` ? Si non (labels courts, cellules 1 caractère type `dir.c`/colonne
fichier), pas de risque de troncature visible — seulement une dérive de
position sub-pixel négligeable, laisser tel quel. Si oui, ajouter
`fCellW`/`fCellH` au struct de vue concerné (même pattern qu'`edit_hex_view_t`)
et router uniquement les boîtes `CLIP` concernées + toute incrustation
positionnée indépendamment d'une ligne continue (curseur, sélection,
surbrillance) — jamais les ancres de colonnes ni le hit-test souris (cf. R30).
Candidats les plus probables par examen rapide du code : `exec_asm.c`
(colonnes hex+désassemblage, lignes potentiellement longues comme le panneau
disasm d'`edit_hex.c` déjà corrigé) et `mount.c` (ligne de propriétés BPB,
`ehex_render_band()` avait un risque comparable avant d'être jugé négligeable
— même calibrage à refaire côté `mount.c`). `dir.c`/`edit_txt.c` dessinent des
caractères/lignes un par un ou dans des boîtes larges (fenêtre entière) —
risque a priori faible, à confirmer plutôt qu'à supposer.

| Proposition | Décision | UC cible |
|-------------|----------|----------|
| P75 (audit CLIP/iCellW dans dir/edit_txt/mount/exec_asm/exec_mem/exec_cpu/exec_mon) | ACCEPTÉ | UC31 |

---

### Session 2026-11-11 — Reprise après 3 mois : état du commit 42 (widgets), revue, plan de reprise

**Contexte** : dernière session consignée le 2026-07-30 (UC14 fini). Le commit
"Test Strategy Change 42" (2026-08-22) n'avait été consigné ni ici ni dans la
mémoire Claude. Les 3 commits suivants (septembre) ne touchent que
`.vscode`/`.gitignore`. Point de départ vérifié le 2026-11-11 : `make tests`
0 failure ; `check_tags.py --strict` **0 erreur** (les 4 erreurs historiques
ST.c/CPU.c/exec.c/gui.c ont disparu) ; 93 tags MISSING, 66 alertes, `[13]`×1
et `[14]`×11 informationnels dans `use_case_02/04/05.c` (fichiers déjà clos,
laissés pour leur prochaine visite).

**Contenu du commit 42** :
- `src/widgets.c/.h` (nouveau) : `wid_widget_t` (vtable `paint`/`destroy`,
  `rect`, `style`, `isVisible`), `wid_root_t` (`base` + `void *children`),
  `wid_label_t` (`base` + `text[256]` + `isBorder`) ; `widget_root_create()`,
  `widget_label_create()`, helper `set_widget_base_attributes()` ; tags
  `[WID]1-8`. Types `ST_WID_ROOT_T`/`ST_WID_LBL_T` enregistrés (`common.h`,
  `utils.c`).
- `gui.c` : `gui_open_window()` crée désormais un root widget aux dimensions
  de la fenêtre (`struct gui_window_s.pWidgets`, `gui_backend.h`) — **donc
  dans le chemin de toutes les vues** ; nouvelle `gui_draw_widgets()`
  (appelée uniquement par `uc03_paint_cb()` à ce jour). Le `paint()` du root
  ne fait qu'un `LOG_TRACE`.
- `use_case_03.c` : `INT-WID-001..003` / `TC-WID-001..007` + rationale
  `[WID]4`.
- Retouches de tags (re-citations, Code Coverage) : `use_case_02/04/05/09/
  11/12/13/14/24A.c`.

**Revue du squelette widgets (Claude, 2026-11-11) — défauts latents, à
corriger dans UC34.1** (les tests passent, aucun de ces chemins n'étant
encore exercé) :
- **W1** — le root widget n'est jamais libéré : `gui_close_window()` ne
  l'appelle pas → fuite à chaque fermeture de fenêtre, toutes vues confondues.
- **W2** — `widget_root_destroy(self)` reçoit `&root->base` (adresse
  *intérieure* à `wid_root_t`, après `ulMagic`/`eObject`) et fait `free(self)`
  → corruption du tas s'il était appelé. Doit retrouver la structure
  englobante et passer par `mem_free()` (allouée par `mem_alloc()`).
  Incohérence voisine : `gui_draw_widgets()` passe `(wid_widget_t*)ptRoot`
  (la structure entière) là où `destroy` attend `&base` — à unifier.
- **W3** — `snprintf((*label)->text, ST_WID_LBL_MAX_STR, text)` : le texte du
  label sert de chaîne de format (un label `"100%"` est mal formé) → `"%s"`.
- **W4** — label : `vTbl.paint`/`vTbl.destroy` jamais initialisés (NULL après
  `mem_alloc()`), `isVisible` à `ST_FALSE` ; le label créé par `use_case_03.c`
  n'est jamais libéré.
- **W5** — `gui_open_window()` : si `widget_root_create()` échoue, retourne
  `ST_ERROR` en laissant la fenêtre ouverte (pas de `gui_close_window()`,
  contrairement au chemin `gui_get_size()` juste au-dessus) ; déclarations au
  milieu du corps (§4.3/§4.5) ; indentation tabulations/espaces mélangée dans
  `widgets.c`.
- **W6** — `gui_draw_widgets()` : le redimensionnement n'est qu'un
  `LOG_INFO("Oooo...")` ; doc `gui.h` incohérente (`piWidth`/`piHeight` au lieu
  de `iWidth`/`iHeight`, `hCtx` non documenté).
- **W7** — `use_case_03.c` : bloc "Deferred tag coverage" périmé (le root EST
  branché depuis le commit 42) ; `[WID]7/8` absents de l'en-tête Code
  Coverage (NOTE `[3]`) ; `[WID]6` MISSING ; `INT-WID-002` annonce "NULL style
  → style par défaut" alors que `TC-WID-005` attend `ST_ERROR` — trancher le
  contrat voulu.

**BUG-16 (suspecté, non confirmé) — décalage graphique dans le bandeau d'info
d'`edit_hex`** (constaté par Tonton Marcel en testant le GUI d'annotation de
secteurs). Piste : `ehex_render_band()` utilise `szTypeName = "—"` (tiret
cadratin, **3 octets UTF-8**) et la note `"(none — CTRL+N ...)"` ; or le
padding `%-22s` et la position des labels cliquables
(`(pHit - szLine1) * fCellW`) comptent en **octets**, pas en caractères
affichés → décalage de 2 cellules des labels FAT1/FAT2/Root/Data à droite du
tiret. À confirmer par un test spy (R27) dans `use_case_09.c` (le bandeau
appartient au module EDIT_HEX), puis corriger — **avant** UC34.2.

**Décisions Tonton Marcel (2026-11-11)** :

| Sujet | Décision | Cible |
|---|---|---|
| Remise à niveau CLAUDE.md + mémoire de tagging réduite (pièges → R25.1) | ACCEPTÉ — fait | — |
| Moteur de widgets dédié (plutôt que rattaché à UC31) | ACCEPTÉ | UC34.1/34.2/34.3 |
| Correctifs W1-W7 | ACCEPTÉ, en corrélation avec UC34 | UC34.1 |
| Reprise campagne tag par tag : `use_case_15A.c` → `use_case_15.c` (test de robustesse désassembleur/assembleur, a priori peu ou pas de nouveaux tags) | ACCEPTÉ | campagne R25 |
| Mise à jour de `gen_graph.py` (format `[MODULE]N`/`INTENT[...]`) | DIFFÉRÉ après la campagne | — |

**Ordre de reprise (proposé par Claude, ACCEPTÉ par Tonton Marcel le 2026-11-11)** :
1. **UC34.1** (socle widgets + W1-W7) — court, et `gui_open_window()` est
   dans le chemin de toutes les vues : on ne laisse pas une fuite/corruption
   latente derrière soi pendant la campagne.
2. **Campagne** : `use_case_15A.c` → `15.c` ; puis IMAGE_ANNOT (`24C.c`) +
   BUG-16 dans `use_case_09.c` ; puis les fichiers non migrés restants
   (16 → 30G, `msg_queue`).
3. **UC31** (dette accumulée : P68, P69, P71, P74, P75, migration `file.c`
   Étape 2, bug JSON `"lba": -1` d'`image_annot.c`) — non commencé hormis
   l'Étape 1 du 2026-07-26 ; sa définition le place après la fin de la
   campagne.
4. **UC34.2 / UC34.3** — après UC31 ; P75 (R30) pourrait être absorbé par
   UC34.3 (un label qui mesure son texte en `fCellW` règle R30 par
   construction) plutôt que corrigé module par module dans UC31.
5. UC32, UC33, puis UC101.

**Points ouverts → À ARBITRER** :
- **`use_case_24C.c`** — proposition Claude : le garder séparé mais comme
  fichier du seul module **IMAGE_ANNOT** (`image_annot.c` : JSON, get/set
  secteur — pur données, sans GUI) ; tout ce qui concerne le **rendu** du
  bandeau (y compris ses 2 tests `[S]` actuels) relève d'EDIT_HEX et va dans
  `use_case_09.c`, qui a déjà `uc09_test_band_and_labels()`. Cohérent avec
  "l'info band fait partie de ce GUI uniquement".
- ~~**`use_case_24C.c`**~~ → **ACCEPTÉ (Tonton Marcel, 2026-11-11)** :
  `24C.c` = module IMAGE_ANNOT seul ; tout le rendu du bandeau → `use_case_09.c`.
- ~~**P75**~~ → **reste dans UC31** (Tonton Marcel, 2026-11-11) ; UC31 sera
  découpé en phases.

**UC30F → projet "quick and dirty" séparé** (décision Tonton Marcel,
2026-11-11) : l'annotation manuelle de GEN.TTP (Phases A-H, comparaison
architecturale, extraction de patterns de `GEN_DISASM.md`) sort de ST4Ever
et part dans un projet VSCode dédié, à la manière de Whatisit — RE manuel,
hors exigences R23-R28. UC30F reste clos dans ST4Ever sur sa Phase 1
(outillage) ; les entrées de ce projet sont les fichiers de
`use_cases/UC30F/` et `GEN_DISASM.md`.

### Arbitrage UC34.1 (2026-11-11) — socle du moteur de widgets

**Objectif (Tonton Marcel)** : concentrer dans `widgets.c` les appels
`renderer_*` qui dessinent le *contenu* des GUI. Un seul fichier tant que le
nombre de widgets reste faible (labels aujourd'hui ; boutons, zones de texte,
cases à cocher/radio éventuellement plus tard) — pas de `widgets_xxx.c` sans
nécessité. Les conteneurs/arrangeurs font partie du modèle : le bandeau
d'`edit_hex` deviendra une rangée de labels collés avec un espacement fixe,
ce qui supprime par construction le chevauchement actuel (BUG-16 : texte de
base + labels redessinés par-dessus à une position calculée en octets).

**Décisions (questions Claude → réponses Tonton Marcel)** :

| Question | Décision |
|---|---|
| Mesure du texte pour un label « taille relative au texte » | Nouvelle primitive `renderer_measure_text()` + backend D2D (`IDWriteTextLayout::GetMetrics`) : exacte MONO et UI, UTF-8, précision fractionnaire (R30 par construction). Ajout pur, aucune signature existante modifiée. |
| Conteneurs dès UC34.1 | Oui : conteneur « rangée » horizontal (espacement + marge intérieure), passe de layout séparée du paint (mesurer → placer → peindre). Grille/colonnes plus tard si besoin. |
| Modèle de l'arbre | Liens intrusifs : `wid_widget_t` commence par `ulMagic`/`eObject` (compatible `CHECK_OBJ`), puis `ptParent`/`ptFirstChild`/`ptNextSibling` ; chaque widget concret a `wid_widget_t` en premier membre (cast widget ↔ concret valide — corrige W2). |
| Souris | Hit-test géométrique `widget_hit_test()` (widget le plus profond sous le point, `iId`/`pUserData` pour la vue) ; pas de dispatch d'événements vers les widgets. |

**Choix de détail pris par Claude (modifiables en relecture)** :
- **Threading (R4)** : le root est créé *avant* le démarrage du thread
  fenêtre (aujourd'hui après → la première `GUI_EVT_PAINT` peut voir
  `pWidgets == NULL`, même classe que P74) et détruit après le join du thread
  (`gui_close_window()` **et** `gui_shutdown()`). Toute autre création/
  modification de widget se fait sur le thread fenêtre (callback de la vue,
  ex. construction paresseuse au premier `GUI_EVT_PAINT`) → aucun mutex.
  *Relecture* : validé, avec une réserve — des informations circuleront
  entre fenêtres, donc certains widgets devront se mettre à jour sur un
  événement/une action d'une **autre** fenêtre. La règle tient si l'autre
  fenêtre ne touche jamais l'arbre directement mais poste un message au
  thread propriétaire, qui applique la mise à jour → **UC34.4**.
- **Coordonnées absolues** (zone client) après layout ; chaque widget porte
  aussi `tVisible` = son rectangle découpé par ceux de ses ancêtres. Paint et
  hit-test utilisent `tVisible` : un widget qui déborde de son conteneur ou
  de la fenêtre est tronqué au bord, un widget entièrement dehors n'est pas
  dessiné.
- **Layout à chaque frame** dans `gui_draw_widgets()`, qui recale le root
  sur la taille courante de la fenêtre (corrige W6).
- **Style `NULL` = style par défaut** (conforme au texte d'origine
  d'INT-WID-002 ; `TC-WID-005` attendait l'inverse). Fond transparent si
  `alpha == 0` (pas de remplissage), pas de bordure si largeur `<= 0` (le
  champ `isBorder` disparaît). Le root est transparent : il ne repeint pas
  par-dessus le contenu de la vue.
- **Widget invisible** : ni dessiné, ni compté dans le placement d'une rangée.
- **Texte de label** tronqué à 255 octets sur une frontière de caractère
  UTF-8 (jamais au milieu d'un caractère multi-octets).
- **Nommage hongrois** (§4.2) appliqué aux champs, qui ne le respectaient pas.
- **Renumérotation `[WID]N`/`INT-WID`/`TC-WID` à partir de 1** : module
  réécrit, cité uniquement par `use_case_03.c`.

**`use_case_03.c` = bac à sable des widgets (Tonton Marcel)** : en plus de
l'API, on y teste la robustesse, les chevauchements, l'affichage au bord de la
fenêtre/du conteneur, la troncature et le dessin réel via les spies D2D (R27),
hors de tout GUI ST4Ever. Les scènes sont construites par le callback de paint
de la fenêtre de test (thread fenêtre), puis inspectées par le thread de test.

### Session 2026-11-11 (suite) — UC34.1 Phase 1 : implémentation et tests

**Livré** :
- `renderer_measure_text()` (`renderer.h/.c` `[RND]24-25`,
  `renderer_backend.h`, `win_D2D.c` `[D2D]26-29` via
  `IDWriteTextLayout::GetMetrics`, stub `LOG_TODO` dans `lx_X11.c`).
- `src/widgets.c/.h` réécrits : `wid_widget_t` (en-tête objet + vtable
  `pfnMeasure`/`pfnArrange`/`pfnPaint` + liens intrusifs + `tRect`/`tVisible`
  + `iId`/`pUserData`), root/row/label, `widget_add_child()`,
  `widget_destroy()` (sous-arbre, compte libéré), `widget_layout()`,
  `widget_paint()`, `widget_hit_test()`, `widget_label_set_text()` ; tags
  `[WID]1-43`. Nouveau type `ST_WID_ROW_T` (`common.h`, `utils.c`).
- `gui.c` : root créé avant le thread fenêtre (`[GUI]13`), libéré dans
  `gui_close_window()` (`[GUI]14`, le log de fermeture donne le nombre de
  widgets libérés) et `gui_shutdown()` (`[GUI]15`) ; `gui_draw_widgets()`
  réécrite (`[GUI]16-17`) ; nouvel accesseur `gui_get_root_widget()`
  (`[GUI]18-19`) ; champ `pWidgets` renommé `ptRootWidget`.
- **W1 à W7 tous corrigés** (W2 par le modèle « base en premier membre »,
  W7 par la réécriture des tests widgets de `use_case_03.c`).
- `use_case_03.c` : `INT-RND-017` (gardes `measure_text`), groupe 4
  (sans fenêtre : création, arbre, layout/clipping/masquage/hit-test avec
  un renderer factice et des widgets FIXED) et groupe 5 (bac à sable en
  vraie fenêtre, 4 scènes vérifiées par spies D2D) — `INT-WID-001..030`,
  `TC-WID-001..111`, `TC-RND-089..092`. L'appel `gui_draw_widgets()` ajouté
  au callback du groupe 3 par le commit 42 est retiré (le groupe 3 reste
  centré sur le renderer).

**Constats vérifiés par les tests** : le tiret cadratin UTF-8 occupe bien
une cellule (`TC-WID-091`, DirectWrite reçoit un seul WCHAR U+2014,
`TC-WID-095`) ; les labels d'une rangée ne se chevauchent jamais
(`TC-WID-093/095`) — c'est le mécanisme qui corrigera BUG-16 en UC34.2.

**Validation** : `make clean && make all` 0 warning ; `use_case_00..14` +
`24A` tous verts ; `check_tags.py --module WID --strict` 0 erreur, **100 %**
(43/43) ; `check_tags.py --strict` global 0 erreur ; aucun nouveau tag
MISSING sur GUI/RND/D2D (les manques restants sont antérieurs : `[GUI]9/10`,
`[RND]11,13-21,23`, `[D2D]6`).

**Flake préexistant identifié (UC02, `TC-TRC-061..064`)** — voir R25.1 :
mesuré sur 15 exécutions isolées de chaque côté, baseline `HEAD` 5 échecs,
version UC34.1 4 échecs → indépendant de cette session.

**Relecture Tonton Marcel (2026-11-11)** : validée — threading OK avec la
réserve inter-fenêtres (→ UC34.4), style `NULL` = défaut OK, renumérotation
WID OK, découpage au bord extérieur de la rangée OK. Flake UC02 à traiter
dans UC31 (bugs multiples, c'est un défaut de test et non de widget).

**État** : **UC34.1 clos.** Suite : campagne de tests, `use_case_15A.c` →
`use_case_15.c`.

### Session 2026-11-11 (suite 2) — Campagne : `use_case_15A.c` → `use_case_15.c` + revue des écarts `as.c` remontés par Whatisit

**Constat de départ** : `use_case_15A.c` ne compilait plus (API
pré-refactor `st_machine_t`/`load_get_state()`, hors `UC_FILES` depuis le
refactor `load.c`) ; son dernier rapport réel donnait 2525 instructions,
**DIFF = 0** mais **DC.W = 20** et **513 PCREL + les branchements vers un
label acceptés sans aucune comparaison**. La liste de « directives
skippées » était du code mort : `SOURCE.S` ne contient **aucune**
directive (vérifié, `TC-DIS-560`) — ce qui échappait réellement à la
comparaison, c'étaient ces catégories acceptées d'office.

**Désassembleur — les 5 dernières instructions 68000 manquantes**
(`disassemble.c`, tags `[DISASM]185-189`, tests unitaires dans
`use_case_14.c` groupe 4, `INT-DIS-126..128`, `TC-DIS-523..537`) :
`ILLEGAL` (`0x4AFC`, slot TAS #imm), `RESET`, `TRAPV`, `MOVE.L An,USP` /
`MOVE.L USP,An` (forme DEVPAC3 avec taille), `STOP #$XXXX` (2 mots ;
1 mot dans le buffer → DC.W). `[DISASM]159` (STOP) ne produit plus DC.W ;
le test « 0x4Exx non reconnu » (`TC-DIS-385`) passe de `0x4E76` (TRAPV,
désormais décodé) à `0x4E74` (RTD, 68010+).

**`use_case_15.c` réécrit (R23-R28)** — 4 groupes, `INT-DIS-129..134`,
`TC-DIS-538..567` (17 [N] + 13 [R]) :
- Groupe 1 : auto-test du comparateur — il accepte les équivalences
  canoniques et **rejette** registre/taille/cible PC±2/branche/abs.W vs
  abs.L/symbole inconnu/valeur immédiate/taille d'index ; un DC.W n'est
  jamais un succès.
- Groupe 2 : `load_file(SOURCE.PRG)` + `disasm_range()` sur tout le
  `.text` (10218 o, 2525 instructions qui pavent exactement la section).
- Groupe 3 : parsing de `SOURCE.S` (2525 instructions, 141 labels résolus
  à l'adresse de l'instruction suivante, 0 directive).
- Groupe 4 : comparaison instruction par instruction — **MATCH 1122,
  EQUIV 1403, DC.W 0, DIFF 0**. Plus aucune catégorie « acceptée sans
  comparer » : `*`/labels résolus, nombres évalués, immédiats masqués à la
  taille, déplacements étendus en signe, listes de registres en masque,
  alias DEVPAC3 (ADD #imm = ADDI, Bcc non suffixé = .S ou .W, DBF = DBRA).
- Fixtures inchangées dans `use_cases/UC15A/` (partagées avec
  `use_case_30E.c`). `use_case_15A.c` supprimé (`git rm`), `use_case_15.c`
  ajouté à `UC_FILES` et à `--strategy-files` de `check_tags.py`.

**Constat trouvé par le comparateur strict (33 cas) → corrigé** : une
cible PC-relative **sous 0** (`*-32766(PC)` à `$852`) était affichée par
le désassembleur sur 24 bits (`$FF8854(PC)`) alors que l'arithmétique
source 32 bits donne `$FFFF8854`. Même adresse sur le bus 24 bits du
68000, mais un assembleur qui calcule en 32 bits (DEVPAC3) obtient un
déplacement `$FF8846` hors plage 16 bits (`as.c`, qui tronque sans
contrôle de plage, retombe par chance sur les bons octets). **Décision
Tonton Marcel 2026-11-11 : afficher en 32 bits signé pour un
réassemblage direct.** Nouveau helper `disasm_fmt_target()`
(`[DISASM]190`) : cible dans `0..$FFFFFF` → `$XXXXXX` (inchangé), sinon
→ `$XXXXXXXX` ; utilisé par d16(PC) / d8(PC,Xn) (`[DISASM]34/35`), Bcc.W /
Bcc.S (`[DISASM]147/148`) et DBcc (`[DISASM]178`). Tests unitaires
`use_case_14.c` groupe 24 (`INT-DIS-135`, `TC-DIS-568..575`, 5 [N] +
3 [R] bornes 0 / `$FFFFFE` / `$1000000`). Le comparateur de
`use_case_15.c` calcule désormais en 32 bits : `TC-DIS-566` attend
`$FFFF8854`, et `TC-DIS-567` [R] vérifie que la forme 24 bits
`$FF8854` est un DIFF. Résultat inchangé : MATCH 1122 / EQUIV 1403 /
DIFF 0 — les 33 cas sont maintenant égaux au sens strict.
`annotate.c` (`annot_extract_hex_target()`, `%x`) lit les 8 chiffres et
écarte de toute façon les cibles hors `.text` ; `edit_hex.c` ne fait
qu'afficher. Même traitement pour l'abs.W étendu en signe, voir
point (e) ci-dessous.

**Validation** : `make clean && make all` 0 warning ; `make tests`
`use_case_00..15` + `24A` tous verts ; `check_tags.py --strict` global
0 erreur ; DISASM 189 tags, les 12 MISSING sont antérieurs (`[DISASM]5,7,
9,12,15,17,18,20-22…`), 185-189 couverts. Les 4 INTENT de
`use_case_15.c` sans tag (comparateur/parsing = helpers locaux) sont
signalés « orphelins » `[12]` — informationnel, attendu.

**Écarts `as.c` remontés par Whatisit** (`../Whatisit/whatisit.md` §2,
reproduits le 2026-11-11 sur `as.c` actuel avec `as_probe`) :

| # | Constat (Whatisit) | Reproduit 2026-11-11 | Nature | Proposition |
|---|---|---|---|---|
| A1 | symbole minuscule dans un EA → 0 sans erreur | oui, et **plus large** : *tout* symbole non défini dans un EA vaut 0 sans erreur (`LEA zz(PC),A0` → `41FA FFFE`, `MOVE.W #undefsym,D0` → `303C 0000`) | **bug critique** (binaire faux en silence) | campagne : migration de `use_case_30B.c` (encodeur EA), R25 étape 3 « bug réel → corriger » ; erreur « undefined symbol » + symboles insensibles à la casse (DEVPAC3) |
| A2 | `as_eval` : seul `label ± const` juste | oui (`DC.W 6-2` → `0006`, `DC.W 2*3` → `0002`) | **bug** (silencieux) | campagne : migration de `use_case_30A.c` (moteur/expressions) ; évaluateur `+ - * / ( )`, erreur sur tout le reste |
| A3 | pas de `Bcc.S` | oui (« undefined label '.S x' ») | lacune | **UC35** |
| A4 | labels locaux `.xxx` non scopés | oui (« already defined ») | lacune | **UC35** |
| A5 | `DCB` non supporté | oui | lacune | **UC35** |
| A6 | chaînes dans `DC.B` | oui | lacune | **UC35** |
| A7 | `ORG` ignoré | non retesté (sans effet en PC-relatif) | lacune | **UC35** |
| A8 | abs < `$8000` sans suffixe → abs.W | oui (`$00000080` → `0080`, `$FFFF8240` → `8240`) | **écart DEVPAC3** (confirmé par Tonton sur DEVPAC3 réel le 2026-11-11 : `MOVE.L #1,$00000080` → `23FC 0000 0001 0000 0080`, abs.L) — binaire différent mais fonctionnellement équivalent | **UC35** : sans suffixe → abs.L, abs.W seulement avec `.W` ; `SOURCE.S` n'en contient aucune (toujours `.W`/`.L` explicite) mais l'aller-retour en dépend (le désassembleur affiche l'abs.L `$00000080` sans suffixe) |
| A9 | sortie PRG seulement | — | lacune | **UC35** (sortie binaire brute, ex. boot sector) |

**Impact sur `use_case_15.c`** (test de robustesse global
assembleur/désassembleur) : aucun aujourd'hui (`SOURCE.S` n'utilise ni
minuscules, ni expressions, ni `.S`, ni locaux, ni `DCB`/chaînes —
c'est pourquoi `use_case_30E.c` est byte-exact malgré A1-A6). Deux
extensions proposées pour UC35 :
1. **Aller-retour** dans `use_case_15.c` (groupe 5) : `SOURCE.PRG` →
   `disasm_range()` → texte → `as.c` → mêmes 10218 octets. Dépend de A3
   (le désassembleur émet `Bcc.S`) et de A8 (abs.L sans suffixe) ; la
   question des cibles 24 bits est réglée (`[DISASM]190`).
2. **Deuxième source de référence `SOURCE2.S`** aux idiomes DEVPAC3 réels
   (minuscules, locaux `.xxx`, `Bcc.S`, expressions, `DCB`, `DC.B "..."`,
   `ORG`, abs sans suffixe) **assemblée par Tonton sur ATARI ST réel** →
   `SOURCE2.PRG` ; `is.S` de Whatisit ne peut pas servir de fixture (code
   Ocean sous copyright, dépôt GitHub public).

**Arbitrage Tonton Marcel (2026-11-11)** :
- (a) A1/A2 → **dans la campagne**, à la migration de `use_case_30B.c`
  (A1) et `use_case_30A.c` (A2) — consigné en gras dans les lignes
  UC30A/UC30B du §6 et dans la mémoire de campagne pour ne pas l'oublier.
- (b) **UC35 validé** (A3-A8, A9, aller-retour UC15, `SOURCE2.S`).
- (c) cibles PC sous 0 → **32 bits signé** pour un réassemblage direct →
  fait (`[DISASM]190`, voir ci-dessus).
- (d) A8 → **écart réel** : DEVPAC3 garde l'abs.L sans suffixe
  (`23FC 0000 0001 0000 0080`) → ajouté au périmètre d'UC35.

- (e) abs.W dont le bit 15 est à 1 (même logique que (c)) : testé par
  Tonton sur DEVPAC3 réel — `MOVE.W $FF8200.W,D0` → **« error : data
  too large »**, seule la forme 32 bits `$FFFF8200.W` est acceptée →
  **fait** : `[DISASM]32` affiche désormais `$FFFFxxxx.W` (au lieu de
  `$FFxxxx.W`) ; attentes mises à jour dans `use_case_11.c`
  (`TC-DIS-032`, `TC-DIS-055`) et `use_case_12.c` (`TC-DIS-254`), INTENT
  `INT-DIS-010` reformulé. Pas de nouveau tag (même branche). Le
  comparateur de `use_case_15.c` réduit l'abs.W à ses 16 bits étendus en
  signe : il accepte les deux formes, c'est UC11/UC12 qui verrouillent
  l'affichage. **Conséquence pour UC35** : `as.c` accepte `$FF8200.W`
  sans erreur (troncature silencieuse, comme pour les déplacements PC) —
  à aligner sur DEVPAC3 (« data too large » si la valeur ne tient pas
  dans un mot signé étendu).

**Validation finale** : `make all` 0 warning ; `make tests` `use_case_00..15`
+ `24A` tous verts (flake UC04 observé avant, voir ligne UC31) ;
`check_tags.py --strict` 0 erreur, 74 alertes (inchangé) ; DISASM
190 tags, 176 référencés, 12 MISSING antérieurs.

**État** : `use_case_15.c` en attente de relecture Tonton Marcel (R25
étape 5) ; prochains numéros libres `[DISASM]191`, `INT-DIS-136`,
`TC-DIS-576`.

### Session 2026-11-14 — Retours Whatisit : débogage sans arrêt, rejeu, échelle de rétro-ingénierie N0-N5

**Sources** : `../Whatisit/whatisit.md` §8 (propositions **P1** « points
d'observation sans arrêt » et **P2** « enregistrement / rejeu des entrées
+ trace par trame ») et §9 (« niveaux de transcription » N0-N5). Pour
éviter la collision avec les P1/P2 historiques d'ST4Ever, elles sont
renumérotées ici **P76** (= Whatisit P1), **P77** (= Whatisit P2),
**P78** (émulation suffisante pour servir d'oracle) et **P79** (outillage
de l'échelle N0-N5). Analyse seule : aucun code modifié.

**Le besoin (Whatisit, étape 5bis)** : sous Steem, chaque point d'arrêt
fige le jeu, il faut F12 pour reprendre et on perd le fil de la partie ;
les mesures de §7.9/§7.10 ont demandé des dizaines d'allers-retours au
débogueur. Ce qu'il faut : déclencher sur un PC **ou une écriture
mémoire**, capturer des zones mémoire et des registres **sans arrêter**,
et relire le tout dans un fichier (scripting) ou en direct dans une
fenêtre.

**État réel d'ST4Ever (vérifié dans le code le 2026-11-14)** :
- `exec.c` (UC25A) : points d'arrêt sur PC seulement, tableau fixe
  `auBP[EXEC_BP_MAX = 8]`, qui arrêtent toujours ; posés depuis la vue
  monitor (touche B) ; pas de commande console, pas de mode sans fenêtre.
- `execute [file]` : uniquement un `.PRG/.TTP/.TOS` chargé par `load.c`,
  toujours avec les vues GUI.
- `CPU.c` : **jeu d'instructions incomplet** — pas d'opérations sur bits
  (BTST/BSET/BCLR/BCHG), ni ABCD/SBCD/NBCD, MOVEP, CHK, TAS, EXG
  (14 `LOG_TODO` « unimplemented ») ; le désassembleur, lui, est complet.
- **Pas de temps machine** : `iCycles = 4` en dur (`TODO(UC22)`),
  `ulCycleCount` jamais incrémenté → aucune notion de trame (VBL).
- **Pas d'interruptions** : MFP 68901 et ACIA 6850 sont des bouchons de
  registres (`ST.c`) ; ni VBL, ni HBL, ni timers, ni clavier/joystick
  (IKBD), ni FDC/DMA. Pas de ROM TOS (P63/P64 à arbitrer).
- Points d'appui existants : `st_write_byte/word/long` (`ST.c`) sont le
  point de passage unique des écritures CPU → crochet naturel des
  *watchpoints* ; `--script file` (UC4.3) pour le scripting ; la vue
  trace (UC4.4, ring buffer + mutex) comme modèle de fenêtre « log en
  direct » ; `shifter_render()` (UC26) et la vue écran (UC27).

**Conséquence principale** : P76 se construit sur le moteur actuel et se
teste sur des PRG, mais **Beach Volley ne tourne pas dans ST4Ever** — il
faut d'abord un CPU complet, des trames, des interruptions, des entrées
et un accès disque (P78). Tant que P78 n'est pas fait, l'oracle N0 de
Whatisit reste Steem.

#### P76 — Points d'observation : arrêt, log, capture, watchpoints (Whatisit P1)

Un **point** = déclencheur + filtre facultatif + action :
- **déclencheur** : PC (comme aujourd'hui) ; **écriture** d'une adresse
  ou d'une plage (crochet dans `st_write_*`) ; plus tard lecture.
- **filtre** : valeur écrite ou valeur d'une case (`$474C = 4`), compteur
  (« la N-ième fois »).
- **action** : `stop` (l'existant) ; `log` (le CPU continue, on capture
  une liste `b:/w:/l:adresse[*n]` + registres, horodatée trame / cycle /
  PC) ; plus tard `hle` (appel d'une fonction C, voir P78 disque).
- **sorties** : fichier CSV (un fichier par point, en-tête fixe =
  colonnes nommées d'après la liste capturée → lisible par Python/Excel
  sans analyse) ; et/ou fenêtre « debug » en direct.

Syntaxe proposée (reprend l'exemple de Whatisit, à figer en Phase 1) :
```
bp    $6CD6                                   ; arrêt (comportement actuel)
log   $67B4  w:$6820 w:$6836*8 l:$138AC regs  ; capture sans arrêt
watch w:$E9AC [=4] [stop | log w:$E90C*2]     ; qui écrit $E9AC ?
log   --file frappes.csv ...                  ; fichier explicite
execute --headless --frames 15000 --script obs.st4   ; sans fenêtre
```
Points de conception : liste dynamique (plus de limite à 8) ; coût nul
quand aucun point n'est posé (un booléen testé dans `st_write_*`) ;
horodatage par cycles tant que la trame n'existe pas (P78/UC37.2 la
fournira) ; la fenêtre debug est mise à jour depuis le thread CPU →
même problème que UC34.4 (message vers le thread fenêtre propriétaire),
à construire sur les widgets UC34.

#### P77 — Enregistrement / rejeu des entrées + trace par trame (Whatisit P2)

Enregistrer clavier/joystick trame par trame pendant une partie, les
rejouer à l'identique, et exporter à chaque trame une liste de zones
mémoire au **même format CSV que P76**. Le couple (rejeu, trace) est
l'**oracle commun** de toute l'échelle N0-N5 : un niveau est fidèle s'il
produit la même trace sur le même rejeu. Exige un **déterminisme
strict** : le temps de la machine ne doit dépendre que des cycles
émulés, jamais de l'horloge de l'hôte ni de l'ordonnancement des
threads (`EXEC_QUANTUM` aujourd'hui en instructions — à vérifier en
Phase 1). Dépend des entrées émulées (UC37.3).

#### P78 — Émulation suffisante pour servir d'oracle N0

Cible : **RAM identique à Steem trame par trame** sur un jeu comme Beach
Volley — pas la précision au cycle des effets raster. Découpage :
1. **CPU 68000 complet** (les instructions manquantes ci-dessus) + cycles
   par instruction raisonnablement justes.
2. **Temps et interruptions** : compteur de cycles → trames (PAL :
   512 × 313 = 160 256 cycles), VBL (autovecteur niveau 4), HBL minimal,
   MFP (timers A-D, interruptions niveau 6).
3. **Entrées** : ACIA 6850 + paquets IKBD (clavier, joystick) depuis le
   clavier / la manette de l'hôte — et depuis un rejeu (P77).
4. **Disque, par paliers** : d'abord **HLE** — `load --raw <fichier>
   <adresse> [--pc <entrée>]` (Whatisit a déjà les fichiers dépackés,
   `out/file2.raw`) + interception du chargeur disque du jeu (point
   d'action `hle` de P76 qui sert les secteurs depuis l'image `.st`) ;
   ensuite seulement un vrai WD1772 + DMA et le boot d'une disquette
   (lié à P63/P64, ROM TOS / EmuTOS).
Jalon de validation proposé : Beach Volley jouable dans ST4Ever et les
21 checksums de RAM de `it.c` retrouvés dans la RAM d'ST4Ever.

#### P79 — L'échelle N0-N5 comme étapes successives de rétro-ingénierie

Whatisit (§9) décrit six niveaux, du binaire émulé au jeu réincarné :

| Niveau | Ce que c'est | Outil ST4Ever proposé | Vérification |
|---|---|---|---|
| N0 émulation | l'oracle | `execute` + P76 + P77 (UC36, UC37, UC38) | — (référence) |
| *analyse* | code/données séparés, routines, graphe d'appels | `analyze --cfg` (UC102B) **étendu aux binaires bruts** + points d'entrée (aujourd'hui pensé pour les PRG ; Whatisit a dû écrire `rdis.py`) | couverture du code exécuté (trace P76) |
| N1 recompilation | 1 instruction = 1 ligne C, registres en variables, RAM du ST | `recomp` : émetteur C depuis le désassembleur ; chaque instruction appelle la **même sémantique que `CPU.c`** (correct par construction) ; sauts indirects → table de tous les labels | RAM identique à N0 trame par trame (P77) |
| N2 transcription par routine | 1 routine = 1 fonction C, RAM aux adresses d'origine (= `it.c` de Whatisit) | `transcribe --skeleton` : une fonction par routine du CFG, l'asm en commentaire, registres en locales ; corps écrits par Claude/Tonton | même trace que N0/N1 |
| N3 modèle structuré | structures C nommées, code dupliqué fusionné | **carte champ ↔ adresse** (JSON) : nomme les captures P76 (`log $67B4 player[0..3]`), renomme les colonnes des traces, génère les `typedef struct` | même trace via la carte |
| N4 refonte d'après les specs | modèle propre, boucle 50 Hz | `scenario` : rejeu + assertions sur la trace (issues attendues) ; écart **mesuré**, pas nul | scénarios tirés des mesures |
| N5 réincarnation | natif, autre plateforme | UC103-UC109 (HAL ; `hal.h` de Whatisit reprend déjà les noms UC103) | jeu comparé |

Trois briques transverses portent toute l'échelle : **le format de trace
CSV** (P76/P77), **la carte champ ↔ adresse** (N3, aussi utile au
débogage) et **`tracediff`** (comparer deux traces, avec la carte pour
aligner les noms). Le format de trace peut être figé tôt : `it.c` de
Whatisit pourrait l'émettre dès maintenant.

**Lien avec la Revival (§8)** : la séquence UC101 → UC102 → UC103 passe
directement du désassemblé annoté au « squelette C portable » sans
échelle de vérification. L'échelle N0-N5 la fournit : UC102 = l'analyse,
UC103 = N2/N3, UC108/UC109 = N5, et la chaîne d'oracles (P77) vérifie
chaque marche contre la précédente. À reporter dans §8.2 après arbitrage.

**Propositions de UC** (lignes ajoutées au §6, toutes **À ARBITRER**) :
- **UC36** Points d'observation (P76) : UC36.1 moteur + commandes
  console + CSV + `execute --headless` (testable sans GUI, sur PRG) ;
  UC36.2 fenêtre debug en direct (après UC34.x, utilise UC34.4).
- **UC37** Émulation oracle N0 (P78) : UC37.1 CPU complet + cycles ;
  UC37.2 trames + VBL/HBL/MFP ; UC37.3 ACIA/IKBD clavier + joystick ;
  UC37.4 disque HLE (`load --raw` + interception), WD1772 réel plus tard.
- **UC38** Rejeu des entrées + trace par trame (P77), après UC37.3.
- **UC39** Outillage de l'échelle (P79) : UC39.1 format de trace +
  `tracediff` ; UC39.2 carte champ ↔ adresse ; UC39.3 recompilateur N1
  (`recomp`) ; UC39.4 squelettes N2 (`transcribe --skeleton`) ;
  `scenario` (N4) à préciser plus tard.

**Ordre recommandé** : UC37.1 (le CPU incomplet bloque tout le reste et
se teste en unitaire) → UC36.1 (+ format de trace UC39.1, pour que
Whatisit l'adopte tôt) → UC37.2/37.3/37.4 (jalon : Beach Volley tourne) →
UC38 → UC36.2 → UC39.2-39.4. Gros chantier : P78 représente l'essentiel
de l'effort.

**En attendant (côté Whatisit, à vérifier dans la doc d'Hatari)** : le
débogueur d'Hatari semble offrir déjà l'essentiel de P1 — options de
point d'arrêt `:trace` (affiche et continue), `:file` (exécute un
fichier de commandes, par ex. des dumps mémoire, à chaque passage),
conditions sur la mémoire et sur un changement de valeur. Il pourrait
servir d'oracle de mesure pour Whatisit en attendant UC36/UC37.

**À ARBITRER (Tonton Marcel)** :
- (a) Création de UC36-UC39 avec ce découpage, ou regroupement différent.
- (b) Place dans l'ordre de reprise (aujourd'hui : campagne → UC31 →
  UC34.2/34.3 → UC32, UC33, UC35 → UC101) ; proposition : UC37.1 et
  UC36.1 juste après la campagne et UC31, UC37.2-37.4 avant UC101 (la
  démo cible UC101 en aura besoin de toute façon).
- (c) Disque : HLE d'abord (proposé), ou WD1772 réel d'emblée.
- (d) Échelle N0-N5 : l'adopter comme méthode de la Revival (§8.2
  révisé) ; N1 (recompilation) fait-il partie du périmètre ?

---

## 8. NOTES à propos de l'extension : ST Revival sur Pi Zero Bare Metal

### 8.1 Vision et objectif

Cette extension prolonge ST4Ever au-delà de l'émulation ATARI ST vers
un "revival" authentique : porter le code d'une démo ST sous forme de
C portable exécutable nativement, sans émulateur 68k, sur trois cibles :

- **Pi Zero bare metal** : cible principale, ARM1176, accès HW direct,
  sans OS — fonctionnellement analogue au TOS (pas de multitasking,
  pas de MMU complexe). C'est la cible la plus contraignante et celle
  qui force la bonne abstraction.
- **PC Windows** : backend Direct2D existant, réutilisé tel quel.
- **PC Linux** : backend X11 existant, réutilisé tel quel.

Le comportement de la démo portée ne sera pas pixel-perfect par rapport
à l'original ST, mais restera fidèle au "feeling" utilisateur : effets
visuels reconnaissables, timing VBL raisonnable, son et inputs présents.

La démo de référence pourrait être l'une des **Cudly Demos** des TCB (The CareBears) (UC101).

### 8.2 Relation avec les UC existants

UC101 change de statut : il n'est plus l'objectif terminal du projet
mais le **point de pivot** entre la phase émulation et la phase revival.
UC101 produit la démo tournant via émulateur ST — cette référence visuelle
et le désassemblé extrait alimentent directement UC102.

Séquence globale révisée :

```

UC1–UC30 Infrastructure ST4Ever (inchangée)
UC101 Démo via émulateur ST — référence visuelle + extraction désasm
UC102 Analyse annotée du désassemblé — patterns automatiques + manuel
UC103 Squelette C portable — flot de contrôle + HAL stubs
UC104 Toolchain cross + harness test PC
UC105 Pi Zero bare metal OS minimal
UC106 Renderer Pi Zero — framebuffer, palette, VBL
UC107 Son + inputs bare metal
UC108 Démo Enchanted Land sur Pi Zero — "revival bare metal"
UC109+ Backend PC natif D2D/X11 — "revival PC sans émulation"
```

**Proposition 2026-11-14 (À ARBITRER)** : adopter l'échelle de
rétro-ingénierie N0-N5 de Whatisit comme méthode de cette séquence
(UC102 = analyse, UC103 = N2/N3, UC108/UC109 = N5), chaque marche
vérifiée contre la précédente par rejeu + trace (UC38, UC39) — voir §7
« Session 2026-11-14 ».

### 8.3 Description détaillée des UC d'extension

**UC102 — Analyse annotée du désassemblé**

UC102 produit une version enrichie du désassemblé UC11–UC14 via deux
niveaux d'analyse :

*Niveau automatique (Claude) :*
Le désassemblé 68k est parcouru par un analyseur de patterns qui détecte
et annote les structures typiques des démos ST avec une probabilité
estimée :

| Pattern détecté | Annotation produite |
|---|---|
| `move.l #handler,$70.w` | `; [VBL_INSTALL ~95%]` |
| Accès `$FF8200`–`$FF827F` | `; [HW: video_base_hi]` etc. |
| Accès `$FF8800`–`$FF8803` | `; [HW: YM2149_reg/data]` |
| Accès `$FFFA00`–`$FFFA2F` | `; [HW: MFP_reg]` |
| `trap #1` + D0 | `; [GEMDOS call: Pterm0 etc.]` |
| `trap #14` + D0 | `; [XBIOS call: Vsync etc.]` |
| `dbra` + bloc `move.w (A0)+,(A1)+` | `; [BLITTER_SOFT ~70%]` |
| Table 32 mots oscillants 0–200 | `; [DATA: sinus_table ~80%]` |
| Densité HW élevée par bloc | `; [BLOCK: graphic_engine ~75%]` |

*Niveau manuel (Tonton Marcel + Claude) :*
Session d'analyse collaborative sur le désassemblé annoté. Claude
propose des identifications de blocs fonctionnels (décompacteur, scroller,
effet raster, loader), Tonton Marcel valide et nomme. Ce travail produit
un désassemblé commenté qui est le matériau source de UC103.

UC102 est le seul UC du projet sans livrable entièrement automatisable —
son critère de clôture est la validation par Tonton Marcel que les blocs
fonctionnels principaux sont identifiés et nommés.

**UC103 — Squelette C portable avec HAL stubs**

À partir du désassemblé commenté UC102, production d'un programme C
répliquant le flot de contrôle et les structures de données de la démo.
Chaque accès HW est remplacé par un appel à une fonction stub HAL :
`hal_set_video_base()`, `hal_vbl_wait()`, `hal_palette_set()`,
`hal_ym_write()`, etc. Le squelette compile et s'exécute sur PC
(avec stubs no-op) sans aucun code HW réel. C'est la HAL qui définit
le contrat entre la logique démo et les backends suivants.

**UC104 — Toolchain cross + harness test PC**

Installation et validation du toolchain `arm-none-eabi-gcc` pour
cross-compilation ARM bare metal. Mise en place d'un harness de test PC :
le même code C portable UC103 compile avec un backend Win/D2D ou X11
(réutilisant l'infrastructure ST4Ever existante) pour valider la logique
sans passer par le Pi Zero. Ce harness est l'équivalent Pi Zero de ce
que l'émulateur ST est pour le 68k.

**UC105 — Pi Zero bare metal OS minimal**

OS bare metal ARM minimaliste fonctionnellement analogue au TOS :
démarrage (vecteurs ARM, stack, BSS clear), UART debug, timer
(émulation VBL à 50 Hz), framebuffer via GPU mailbox BCM2835,
pas de multitasking, pas de MMU. Le critère de clôture est l'affichage
d'un écran de couleur unie synchronisé VBL sur Pi Zero réel.

**UC106 — Renderer Pi Zero**

Implémentation des fonctions HAL vidéo sur Pi Zero : framebuffer RGB,
modes basse/moyenne résolution ST simulés, palette 16 couleurs,
synchronisation VBL. Réutilise les interfaces HAL définies en UC103.

**UC107 — Son + inputs bare metal**

Émulation YM2149 logicielle via un émulateur AY-3 open source (~300
lignes C, ex. `ayumi` ou équivalent) tournant sur le cœur ARM ; la
sortie PCM est envoyée vers le PWM BCM2835. Cette approche donne un
timing plus prévisible qu'une attaque directe du PWM et un son plus
fidèle qu'une approximation par registres. Lecture clavier/joystick
via GPIO ou USB HID minimal. Complète la HAL pour tous les services
requis par la démo.

**UC108 — Démo cible sur Pi Zero bare metal**

Intégration complète : code C UC103 + HAL UC105–UC107 + toolchain UC104.
La démo (choisie en UC101, voir §8.4) s'exécute sur Pi Zero bare metal.
Critère de clôture : comportement visuel et sonore reconnaissable par
rapport à la référence émulateur UC101. C'est l'objectif terminal de
la branche Pi Zero.

**UC109+ — Backend PC natif D2D/X11**

La HAL étant définie et validée sur Pi Zero (le cas le plus contraint),
l'implémentation du backend PC est l'ajout d'une nouvelle plateforme
dans l'architecture existante ST4Ever. La démo tourne sur PC sans
émulateur 68k — c'est l'objectif §1 original du projet.

### 8.4 Recommandations spécifiques à l'extension

**R_EXT_1 — HAL comme contrat inter-UC**
Les signatures des fonctions HAL définies en UC103 sont contractuelles :
elles ne changent pas entre UC104 et UC109. Tout besoin nouveau d'une
démo future s'ajoute à la HAL sans modifier l'existant.

**R_EXT_2 — Pi Zero comme cible de référence, pas PC**
La HAL est dimensionnée par les contraintes Pi Zero (pas de float HW,
mémoire limitée, pas d'OS). Le backend PC ne peut qu'être plus simple,
jamais plus contraint. Concevoir pour Pi Zero d'abord garantit la
portabilité descendante.

**R_EXT_3 — UC102 : livrable = fichier .s annoté**
Le désassemblé commenté UC102 est versionné dans `use_cases/UC102/`
au même titre que les fixtures UC01. C'est la source de vérité pour
UC103 — toute modification de l'analyse se fait sur ce fichier.

**R_EXT_4 — Harness PC UC104 : réutiliser gui.c/renderer.c**
Le harness de test PC n'est pas un nouveau projet — c'est une nouvelle
cible dans le Makefile ST4Ever existant, avec un backend `pi0_pc/`
ajouté à côté de `win/` et `linux/`. La logique de threading et de
message queue est réutilisée telle quelle.

**R_EXT_5 — Sélection de la démo cible (décision UC101)**
La démo cible n'est pas fixée avant UC101 ; elle est choisie pendant
cet UC à partir de trois candidats explorés avec ST4Ever lui-même :

| Candidat | Source | Critères à vérifier en UC101 |
|---|---|---|
| Effet issu de `ggnkua/Atari_ST_Sources` | GitHub — sources ST collectées | < 10 Ko .text, pas d'opcodes illégaux, pas STE |
| Démo custom basée sur tutoriaux Perihelion (`nguillaumin/perihelion-m68k-tutorials`) | GitHub + site html | VBL + palette + YM2149 + scroll ; code conçu pour la HAL |
| FujiBoink (`larsbrinkhoff/FujiBoink`) | GitHub — source disponible | Inspecter taille .text et features HW |

Critère de sélection : section `.text` < 10 Ko, pas d'opcode STE ni
illégal, couvre VBL + Shifter + YM2149. La démo custom Perihelion est
le choix le plus sûr si aucun candidat "historique" ne satisfait les
critères — son code pédagogique maximise l'utilité éducative d'UC102.

**R_EXT_6 — Émulateur YM2149 : préférer un soft émulateur ARM**
Plutôt qu'une attaque directe du PWM BCM2835 par registres YM2149,
UC107 intègre un émulateur AY-3/YM2149 open source (ex. `ayumi`,
MIT License, ~400 lignes C portable) qui génère un buffer PCM envoyé
au PWM. Avantages : timing prévisible, son plus fidèle, portabilité
vers le backend PC (même émulateur, sortie vers SDL_audio ou PortAudio
en UC109). La HAL expose `hal_ym_write(reg, val)` — l'implémentation
sous-jacente (émulateur soft vs accès direct) est transparente pour
UC103.
