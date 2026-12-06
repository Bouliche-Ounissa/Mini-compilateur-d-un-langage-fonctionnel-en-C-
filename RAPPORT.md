# Rapport — Mini-compilateur d'un langage fonctionnel (en C)

TP Compilation — Ing 4

> Ce rapport explique **les principes** derrière chaque étape, puis montre
> **ce que fait le code** avec les vrais résultats du programme.

---

## 1. Vue d'ensemble : qu'est-ce qu'un compilateur ?

Un compilateur transforme un texte (le programme source) en autre chose
(ici : du *code intermédiaire*) en passant par plusieurs **phases**. Chaque phase
prend le résultat de la précédente :

```
 texte source
     │  1. Analyse lexicale   (lexer.c)     texte  → liste de tokens
     ▼
  tokens
     │  2. Analyse syntaxique (parser.c)    tokens → AST
     ▼
   AST
     │  3. Analyse sémantique (sema.c)      AST → table des symboles (portée)
     │  4. Inférence de types (typecheck.c) AST → types de toutes les expressions
     ▼
   AST annoté
     │  5. Génération de code (codegen.c)   AST → code à trois adresses
     ▼
 intermediate_code.txt
```

Correspondance avec les 10 questions du TP :

| Question du TP | Fichier / fonction |
|---|---|
| 1. Construire l'AST | `lexer.c` + `parser.c` (`parse_program`) |
| 2. Afficher l'AST | `ast.c` (`print_ast`) |
| 3. Environnement des identificateurs | `sema.c` (`build_environment`, `print_environment`) |
| 4. Inférence et vérification des types | `typecheck.c` (`typecheck_program`) |
| 5. Afficher les types déduits | `typecheck.c` (`print_types`) |
| 6. Code des expressions | `codegen.c` (`gen_expr`, cas `E_BINOP`, `E_IF`, `E_LET`) |
| 7. Code des fonctions anonymes | `codegen.c` (cas `E_FUN`) |
| 8. Code des applications | `codegen.c` (cas `E_APP`) |
| 9. Code de la fonction récursive `fact` | `codegen.c` (cas `DECL_REC`) |
| 10. Sauvegarde dans `intermediate_code.txt` | `main.c` + `write_tac` |

---

## 2. Compiler et exécuter

```bash
make              # ou : gcc -std=c99 -o minicomp src/*.c
./minicomp tests/exemple.mf intermediate_code.txt
```
Sous Windows (MinGW) : `gcc -std=c99 -o minicomp.exe src/*.c` puis `minicomp.exe tests\exemple.mf`.

Le programme affiche toutes les étapes à l'écran et écrit le code final dans
`intermediate_code.txt`.

**Note sur la syntaxe :** la grammaire du TP n'a pas de séparateur entre déclarations.
Comme `let a = 5` suivi de `x` pourrait se lire `5 x` (une application !), on termine
chaque déclaration par un `;` (optionnel mais recommandé). Les commentaires s'écrivent
`(* ... *)`.

---

## 3. Phase 1 — Analyse lexicale (`lexer.c`)

**Principe.** L'ordinateur voit le programme comme une suite de caractères. Le lexer
les regroupe en **tokens** (« mots » du langage) :

```
let x : int = 5;
→ LET  IDENT(x)  COLON  TINT  EQ  INT(5)  SEMI
```

Un token = un *type* (`T_LET`, `T_INT`...), son *texte* et sa *ligne* (pour les messages d'erreur).

**Ce que fait le code :**
- ignore espaces, retours à la ligne et commentaires `(* *)` ;
- lit un nombre : `123` → `T_INT`, `3.14` → `T_FLOAT` (un point suivi d'un chiffre) ;
- lit un mot `[a-zA-Z_][a-zA-Z0-9_']*` puis cherche s'il est dans la table des
  mots-clés (`let`, `rec`, `in`, `if`, `then`, `else`, `fun`, `true`, `false`, `int`,
  `float`, `bool`) : sinon c'est un identifiant ;
- pour les symboles, regarde **deux caractères** quand il le faut : `-` ou `->`,
  `=` ou `==`, `<` ou `<=`, `>` ou `>=`, `!=`.

---

## 4. Phase 2 — Analyse syntaxique et AST (`parser.c`, `ast.h`)

### 4.1 L'AST
L'**arbre syntaxique abstrait** représente la *structure* du programme en
supprimant les détails inutiles (parenthèses, `;`). Exemple : `3 + 4 * 2`

```
BinOp(+)
├── Int(3)
└── BinOp(*)
    ├── Int(4)
    └── Int(2)
```
Le `*` est plus bas dans l'arbre : il sera calculé **avant** le `+`. L'arbre encode
donc les priorités.

En C, un nœud est la structure `Expr` : un champ `kind` (`E_INT`, `E_BINOP`,
`E_IF`, `E_FUN`, `E_LET`, `E_APP`...) et des pointeurs `a`, `b`, `c` vers les
sous-expressions. Les déclarations sont des `Decl` (`DECL_LET`, `DECL_REC`, `DECL_EXPR`).

### 4.2 Descente récursive
**À chaque règle de la grammaire correspond une fonction C** qui appelle les
fonctions des règles qu'elle utilise :

| Règle de grammaire | Fonction |
|---|---|
| `Expr` | `parse_expr` |
| `IfExpr` / `FunExpr` / `LetInExpr` | `parse_if` / `parse_fun` / `parse_letin` |
| `Comparaison` | `parse_comparison` |
| `Addition` | `parse_add` |
| `Multiplication` | `parse_mul` |
| `Application` | `parse_application` |
| `Atom` | `parse_atom` |

**Les priorités viennent de l'imbrication** : `parse_add` appelle `parse_mul`, qui
appelle `parse_application`. Donc `*` est « plus profond » (plus prioritaire) que `+`,
et l'application de fonction (`f x`) est plus prioritaire que tout : `n * fact (n-1)`
= `n * (fact (n-1))`.

**`parse_expr` choisit la règle selon le premier token** : `if` → `parse_if`,
`fun` → `parse_fun`, `let` → `parse_letin`, sinon → `parse_comparison`.

### 4.3 Deux difficultés (bonnes questions de soutenance !)

**a) Récursivité à gauche.** La règle `Application ::= Application Atom | Atom` se
rappelle elle-même *en premier*. Écrite telle quelle en C, la fonction s'appellerait à
l'infini. On la transforme en boucle : lire un `Atom`, puis tant qu'un autre atome
suit, construire un nœud `App(gauche, nouvel_atome)`.
Résultat : `f a b` = `(f a) b` (associativité à gauche) :

```
App
├── App
│   ├── Var(add)
│   └── Int(3)
└── Int(4)
```
Même technique pour `+ - * /` avec `(...)*` : boucle `while`.

**b) `let x = e` (déclaration) contre `let x = e in e2` (expression).** Les deux
commencent pareil. Le parseur lit `let x = e`, puis regarde le token suivant : si
c'est `in`, c'était une expression let-in ; sinon, une déclaration.

---

## 5. Phase 3 — Environnement des identificateurs (`sema.c`)

**Principe.** Quand on écrit `x + 1`, il faut savoir *à quelle déclaration* se
rapporte `x`. C'est la **résolution de portée**. On construit une **table des symboles**.

**Un symbole** (`Symbol`) = nom, genre (variable / fonction / paramètre), type, portée
(globale ou locale à quelle fonction), et un nom unique pour le code final
(`n`, `n_1`... si le même nom est réutilisé, c'est le *masquage* ou *shadowing*).

**L'environnement** est une liste chaînée : on y ajoute les symboles visibles. Pour
chercher un nom, on part du plus récent : la déclaration la plus récente masque les
anciennes.

**Règles de portée appliquées :**
- `let x = e` : `x` n'est visible **qu'après** `e` (on analyse `e` d'abord) ;
- `let rec f ...` : `f` est visible **dans son propre corps** (sinon pas de récursion) ;
- `fun x -> corps` : `x` n'est visible que dans `corps` ;
- identifiant inconnu → erreur « non déclaré ».

**Fermetures (variables capturées).** Dans `let a = 2 in (fun k -> k + a) x`, la
fonction anonyme utilise `a`, qui n'est pas à elle mais à la fonction englobante.
On dit que `a` est **capturée**. Le code repère cela : si une variable est locale à
une autre fonction que celle courante, on l'ajoute aux captures. Sortie du programme :

```
Variables capturées (fermetures) :
  __lambda3 capture : a        (add = fun a -> fun b -> a + b)
  __lambda5 capture : a_1
```

---

## 6. Phase 4-5 — Inférence et vérification des types (`typecheck.c`)

### 6.1 Le problème
Dans `fun n -> n + 1`, personne n'écrit le type de `n`. Le compilateur doit le **deviner**
(inférence) tout en **vérifiant** que le programme est cohérent (pas de `1 + true`).

### 6.2 Les outils
- Types : `int`, `float`, `bool`, `T1 -> T2` (fonction), et **variable de type** `'t0`
  = « type inconnu pour l'instant ».
- **Unification** `unify(A, B)` : rend les deux types égaux.
  - `'t0` avec `int` → on note `'t0 := int` ;
  - `int` avec `int` → rien à faire ;
  - `int` avec `bool` → **erreur de type** ;
  - `A1->R1` avec `A2->R2` → on unifie `A1/A2` puis `R1/R2` ;
  - **test d'occurrence** : `'t0` avec `'t0 -> int` est refusé (type infini).
    Exemple : `fun x -> x x` donne bien « type récursif infini ».

### 6.3 Règles de typage (une par construction de l'AST)

| Expression | Règle |
|---|---|
| `5`, `3.14`, `true` | `int`, `float`, `bool` |
| variable `x` | type enregistré dans l'environnement |
| `a + b` (`- * /`) | `a` et `b` de **même** type (int ou float) ; résultat = ce type |
| `a < b` (`> <= >= == !=`) | même type ; résultat `bool` |
| `if c then a else b` | `c : bool` ; `a` et `b` de même type ; résultat = ce type |
| `fun x -> e` | `x : 't_nouveau` ; type = `'t_nouveau -> type(e)` |
| `let x = v in e` | type(x) = type(v) (et l'annotation si elle existe) ; résultat = type(e) |
| `f a` | on exige `type(f) = type(a) -> 'r` (r nouveau) ; résultat `'r` |

### 6.4 Exemple pas à pas : `let inc = fun n -> n + 1`
1. `n` reçoit `'t0`.
2. Dans `n + 1` : `n : 't0`, `1 : int` → `unify('t0, int)` donc `'t0 := int`.
3. `n + 1 : int`. Donc `fun n -> n + 1 : int -> int`. ✔ (affiché : `val inc : int -> int`)

### 6.5 Exemple : `fact 5`
`fact : int -> int`, `5 : int`. On exige `int -> int = int -> 'r` → `'r := int`. Résultat : `int`.

### 6.6 Résultat affiché par le programme
```
  val x        : int
  val pi       : float
  val inc      : int -> int
  val add      : int -> int -> int
  val fact     : int -> int   (fonction récursive)
  val r3       : int
```
`add : int -> int -> int` signifie « une fonction qui prend un int et renvoie une
fonction `int -> int` » (fonctions *curryfiées*).

### 6.7 Limites assumées (à mentionner en soutenance)
- Pas de **polymorphisme** : `let id = fun x -> x` n'est pas utilisable à la fois sur
  `int` et `bool` (il faudrait la généralisation de Hindley-Milner complet).
- Un opérateur `+` appliqué à un type encore inconnu le force à `int`
  (règle de « défaut » simple).
- Pas de conversion automatique int→float : `1 + 2.0` est une erreur (comme en OCaml).

---

## 7. Phases 6-9 — Code à trois adresses (`codegen.c`)

### 7.1 Principe
Le **code à trois adresses** (TAC) est un code simple où chaque instruction fait **une
seule opération** avec au plus 3 « adresses » (variables/constantes) :

```
t1 = b * c
t2 = a + t1
```
Les expressions imbriquées sont décomposées avec des **variables temporaires**
`t1, t2...`. C'est proche du langage machine, mais indépendant de la machine.

La fonction centrale est `gen_expr(e)` : elle **émet** les instructions de `e` et
**retourne** le nom de la variable (ou constante) contenant le résultat. Pour un
`BinOp` : on génère la gauche, la droite, puis `t = gauche op droite`.

### 7.2 Étape 6 — Expressions
`let y = 3 + 4 * 2` donne :
```
t1 = 4 * 2
t2 = 3 + t1
y = t2
```
Les flottants utilisent des opérateurs « pointés » : `t4 = pi *. 2.0`.

**`if c then a else b`** devient des **sauts** :
```
    t1 = x > 2
    ifFalse t1 goto L3      ; si la condition est fausse → else
    t2 = 1                  ; branche then
    goto L4                 ; on saute le else
  L3:
    t2 = 0                  ; branche else
  L4:
    flag = t2               ; suite du programme
```
`L3`, `L4` sont des **étiquettes** (labels).

### 7.3 Étape 7 — Fonctions anonymes
`fun n -> n + 1` est compilée en **fonction séparée** `__lambda1`, et à l'endroit où
elle apparaît, on crée une **fermeture** :
```
function __lambda1(n)  ; captures: []
    t1 = n + 1
    return t1
end __lambda1
...
    t5 = closure __lambda1 []     ; dans main
    inc = t5
```
Une **fermeture** = code de la fonction + valeurs des variables extérieures qu'elle utilise
(la liste entre crochets). Pour `add = fun a -> fun b -> a + b`, la lambda interne
capture `a` :
```
function __lambda2(a)  ; captures: []
    t1 = closure __lambda3 [a]
    return t1
function __lambda3(b)  ; captures: [a]
    t1 = a + b
    return t1
```

### 7.4 Étape 8 — Applications
`f x` : on envoie l'argument avec `param`, puis on appelle avec `call` :
```
    param 10
    t7 = call inc, 1          ; inc 10
```
Le `1` = nombre d'arguments. `add 3 4` = `(add 3) 4` : **deux appels** successifs,
le premier retourne une fermeture :
```
    param 3
    t8 = call add, 1
    param 4
    t9 = call t8, 1
```

### 7.5 Étape 9 — Fonction récursive `fact`
```
function fact(n_1)
    t1 = n_1 <= 1
    ifFalse t1 goto L1
    t2 = 1
    goto L2
  L1:
    t3 = n_1 - 1
    param t3
    t4 = call fact, 1        ; appel récursif : un call comme les autres
    t5 = n_1 * t4
    t2 = t5
  L2:
    return t2
end fact
```
La récursivité ne demande **rien de spécial** en code intermédiaire : la fonction
s'appelle par son nom (`call fact`). Ce qui la rend possible est la phase 3 (le nom
`fact` est visible dans son corps).

### 7.6 Étape 10 — Fichier
`write_tac` écrit le code d'abord à l'écran, puis dans `intermediate_code.txt`
(même fonction, deux destinations : un `FILE *` différent).

---

## 8. Récapitulatif de l'exécution sur `tests/exemple.mf`

Les 14 déclarations sont lues, 20 symboles créés, 5 fonctions anonymes + `fact`
générées, et tous les types sont déduits sans erreur. Voir `intermediate_code.txt`
pour le résultat complet.

**Tests d'erreurs fournis :**
```
$ ./minicomp tests/erreur_type.mf       # let a = 1 + true;
Erreur (ligne 2) : types incompatibles dans l'opérateur '+' : 'int' et 'bool'

$ ./minicomp tests/erreur_portee.mf     # let a = y + 1;
Erreur (ligne 2) : identifiant 'y' non déclaré
```

---

## 9. Questions probables du jury (et réponses courtes)

1. **Différence entre arbre syntaxique concret et abstrait ?** L'abstrait ne garde pas
   les détails de notation (parenthèses, `;`) : seulement la structure.
2. **Pourquoi la descente récursive est-elle possible ici ?** La grammaire est LL(1) :
   le premier token suffit à choisir la règle (après suppression de la récursivité à gauche).
3. **Comment les priorités sont-elles gérées ?** Par l'empilement des règles
   (Comparaison > Addition > Multiplication > Application).
4. **Qu'est-ce que l'unification ?** Rendre deux types identiques en instanciant les
   variables de type ; échec si les types sont incompatibles.
5. **Pourquoi des temporaires ?** Pour que chaque instruction ait au plus 3 adresses.
6. **Qu'est-ce qu'une fermeture ?** Une fonction + les variables extérieures qu'elle capture.
7. **Comment est compilée la récursivité ?** Comme un appel normal ; la visibilité du nom
   dans son corps est assurée par l'environnement.
8. **Limites ?** Pas de polymorphisme, pas de conversion int/float, pas d'exécution du
   code généré (le TP demande seulement la génération).

---

## 10. Structure du projet

```
minicomp/
├── Makefile
├── RAPPORT.md              ← ce fichier
├── intermediate_code.txt   ← code 3 adresses généré (exemple)
├── src/
│   ├── util.c/.h           mémoire, chaînes, erreurs
│   ├── lexer.c/.h          phase 1 : tokens
│   ├── ast.c/.h            types, AST, affichage de l'AST
│   ├── parser.c/.h         phase 2 : AST (descente récursive)
│   ├── sema.c/.h           phase 3 : environnement / portée
│   ├── typecheck.c/.h      phase 4-5 : inférence de types
│   ├── codegen.c/.h        phases 6-10 : code à trois adresses
│   └── main.c              enchaîne les étapes
└── tests/
    ├── exemple.mf          programme complet
    ├── erreur_type.mf      erreur de type volontaire
    └── erreur_portee.mf    erreur de portée volontaire
```
