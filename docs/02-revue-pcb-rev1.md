# Revue du PCB d'origine (linky-final rév. 1.0, Gerber du 29/08/2026)

> Revue du PCB electrocodeur (Wemos D1 mini Pro). Les corrections ont été intégrées dans la rév. 2 (voir [PCB rév. 2](04-pcb-rev2-cahier-des-charges.md)).

Caractéristiques de la carte : 43,7 × 27,4 mm, 2 couches, plan de masse sur les deux faces, 2 trous M2 non métallisés, LIC (C2, C3, C4, C6) sur la face inférieure, sous le Wemos.

## Points à corriger (par priorité)

| # | Problème | Correction proposée |
|---|---|---|
| 3 | **Les LIC 3,8 V sont chargés par un LDO 5 V** (MCP1702-5.0). Pas de condensateur céramique en sortie du LDO (spécifié pour 1 à 22 µF). | Soit LDO 3,3 V + LIC, soit LDO 5 V + supercondensateur 5,5 V (choix retenu). Ajouter 1 à 10 µF céramique au plus près de VOUT. |
| 1 | **Du cuivre sous l'antenne** du Wemos, sur les deux faces, avec 2 trous de fixation dans cette zone : portée réduite, plus de répétitions, plus d'énergie. | Zone d'exclusion du cuivre sur les deux couches. Antenne idéalement en bord de carte. Vis en nylon. |
| 2 | **Aucun marquage I1 / I2 / A sur le bornier.** | Sérigraphier « I1 I2 A », le nom de la carte, la version et la date. |
| 4 | **H1 (D0–RST) et H2 (TIC → RX) sur la face inférieure**, difficiles d'accès. H1 est un cavalier direct. | Rendre H1/H2 accessibles, D0 → RST par 470 Ω–1 kΩ. *(Supprimés sur ESP32-C3.)* |
| 6 | **4 LIC = 100 F** : environ 1 h de charge avant le premier envoi. | Réserve plus petite (1,5 F en rév. 2 : ≈ 4 min). |
| 7 | **Pas de protection ESD** sur le bornier. | TVS bidirectionnelle entre A et I1 (SMAJ20CA en rév. 2). |
| 5 | **Sérigraphie** : chevauchements, traits hors carte, désignations peu claires. | DRC sérigraphie. |

Autres améliorations : vias de couture, suppression des îlots de cuivre, points de test (RX TIC, rail, 3V3, GND), plot de debug.

## Le choix d'electrocodeur : CDE DGH155Q5R5 (5,5 V / 1,5 F)

Dans sa vidéo, l'auteur a abandonné les LIC au profit d'un **Cornell Dubilier DGH155Q5R5** (EDLC 5,5 V double cellule). Avec un LDO 5 V, c'est **une solution cohérente** :
- 5,5 V nominal, ESR 0,16 Ω, fuite environ 12 µA, plage −40 / +85 °C ;
- pas de tension minimale : la décharge complète ne l'abîme pas ;
- première charge en quelques minutes.

Contreparties : environ 9,6 J utilisables entre 5,0 et 3,5 V, pas assez pour le portail Wi-Fi sans USB (environ 1 minute). La configuration se fait donc avec l'USB branché.

## Démarrage automatique sans interrupteur (coupure basse tension avec hystérésis)

**Pourquoi il fallait un interrupteur et 10 minutes d'attente** : si l'ESP est branché pendant que le condensateur se charge, il essaie de démarrer trop tôt et reste bloqué dans un état à moitié allumé qui consomme autant que ce que fournit la TIC (≈ 20 mA) : le condensateur ne se charge jamais.

**La solution** : un interrupteur électronique qui ne branche l'ESP que lorsque le condensateur est assez chargé, et ne le débranche que lorsqu'il est presque vide.

- U5 : **TLV3012B** (TI), comparateur avec référence 1,242 V intégrée, sortie push-pull, ≤ 3,1 µA.
- Q2 : **BSS138** ; Q3 : **AO3401A** (transistor P, coupe l'alimentation de l'ESP).
- R5 = 2,00 MΩ (rail → IN+) ; R6 = 1,00 MΩ (IN+ → GND) ; R7 = 9,53 MΩ (OUT → IN+, hystérésis) ; R8 = 1 MΩ (grille de Q3 → rail) ; 10 nF de IN+ vers GND.
- **Mise en marche à 3,99 V, arrêt à 3,30 V**, environ 3 µA au total.

Formules :
- `Von = 1,242 × (1 + R5 / (R6 ∥ R7))`
- `Voff = 1,242 × (1 + (R5 ∥ R7) / R6)`
- Variante 4,63 / 3,41 V : R5 = 2,37 M, R7 = 6,65 M.

Alternative intégrée, plus chère : circuit de récupération d'énergie (TI BQ25570, e-peas AEM), à vérifier face aux tensions de la TIC à vide.
