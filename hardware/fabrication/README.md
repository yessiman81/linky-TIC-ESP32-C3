# Fabrication JLCPCB (rév. 2.3)

- `linky-rev2.3-gerbers.zip` : gerbers et perçages.
- `BOM_linky-rev2_JLCPCB.csv` : nomenclature avec les références LCSC vérifiées (décembre 2026).
- `CPL_linky-rev2_JLCPCB.csv` : positions des composants (face supérieure).

## Références LCSC retenues

Les résistances et condensateurs sont pris en **« Basique »** autant que possible : JLCPCB facture des frais de chargement pour chaque référence « Étendu ».

| Repère | Valeur | LCSC | Type | Remarque |
|---|---|---|---|---|
| C1, C6 | 100 nF | C14663 | Basique | 50 V X7R |
| C2 | 1 µF 0805 | C28323 | Basique | 50 V X7R |
| C4 | 4,7 µF 0805 | C1779 | Basique | 25 V X5R |
| C5 | 10 nF | C57112 | Basique | |
| D1 | BAT54C | C22466350 | Étendu | |
| D2 | BAT54A | C7502690 | Étendu | |
| D3 | SMAJ20CA | C19077540 | Étendu | bidirectionnelle |
| Q1 | 2N7002 | C8545 | Basique | |
| Q2 | BSS138 | C7420339 | Étendu | |
| Q3 | AO3401A | C15127 | Basique | |
| R1 | 680 Ω | C23228 | Basique | |
| R2 | 4,7 kΩ | C23162 | Basique | |
| R3 | 10 kΩ | C25804 | Basique | |
| R5 | 2 MΩ **1 %** | C22976 | Basique | seuil UVLO : **ne pas accepter une 5 %** |
| R6, R9 | 1 MΩ 1 % | C22935 | Basique | |
| R7 | **10 MΩ** 1 % | C7250 | Basique | remplace 9,53 MΩ (introuvable) |
| R8 | 1 MΩ | C22935 | Basique | |
| R10 | 470 kΩ 1 % | C23178 | Basique | mesure de tension |
| U2 | HT7550-1 | C16106 | Étendu | SOT-89 |
| U3 | LTV-814S-TA1-A | C108051 | Étendu | optocoupleur CMS (DIP-4 gull-wing), rang A |
| U5 | TLV3012BIDBVR | C20345924 | Étendu | indispensable (UVLO) |
| U6 | LM66100DCKR | C2869734 | Étendu | |

## Historique des révisions du PCB

- **rév. 2.3** (15/12/2026) : U3 en CMS (voir ci-dessous), R7 = 10 MΩ, rotations CPL corrigées, nom de l'auteur (YESSIMAN81 / GITHUB.COM/YESSIMAN81) sérigraphié au dos, repères de sérigraphie replacés sans chevauchement (C5 et R8 décalés de 1,6 mm à droite, points de test TP1–TP4 descendus de 0,2 mm, carte reroutée).
- **rév. 2.2** : récepteur TIC PC814A / R1 680 Ω / R2 4,7 kΩ, idéal-diode LM66100 (anti-retour USB).

## U3 : optocoupleur en CMS (rév. 2.3)

Le Sharp PC814A traversant est arrêté et le LTV-814-A traversant est en rupture chez Mouser. U3 passe donc en **LTV-814S-TA1-A** (même puce que le LTV-814-A, pattes pliées pour la pose en surface), posé par JLCPCB.

- Nouvelle empreinte `linky:SMDIP-4_W9.3mm` : pastilles 1,6 × 1,3 mm, pas 2,54 mm, entraxe des rangées 9,3 mm. Elle accepte aussi le Vishay SFH620A-2X007 ou un PC814 « option I ».
- U3 centré en (14,6 ; 19,5), Q1 décalé de 1,1 mm vers la droite pour faire de la place ; carte entièrement reroutée (0 défaut d'isolement, tous les réseaux connectés).
- Brochage inchangé : 1–2 LED tête-bêche, 3 émetteur, 4 collecteur. Les valeurs R1 = 680 Ω et R2 = 4,7 kΩ restent valables.

## R7 : 10 MΩ au lieu de 9,53 MΩ

| R7 | Démarrage | Arrêt |
|---|---|---|
| 9,53 MΩ (calcul d'origine) | 3,99 V | 3,30 V |
| 10 MΩ (retenue) | 3,97 V | 3,31 V |

Simulation `simulations/t2_alim.py` avec les tolérances à 1 % : marche 3,89–4,08 V, arrêt 3,23–3,38 V, hystérésis minimale 0,64 V. Aucun effet sur le fonctionnement.

## À souder soi-même (non posés par JLCPCB)

- C3 : supercondensateur 1,5 F / 5,5 V (CDE DGH155Q5R5 chez Mouser, ou CAP-XX HY25R58E22V155RN) ;
- J1 : bornier 3 points au pas de 5 mm ;
- J2, J3 : barrettes femelles 1 × 8 au pas de 2,54 mm ;
- la carte LOLIN C3 Mini v2.1.

## Pièges vus dans l'outil BOM de JLCPCB

- L'outil propose parfois une **5 %** pour une valeur demandée à 1 % (vu pour R5 : RTT03205JTP). Vérifier la colonne tolérance.
- Il remplace parfois une pièce « Basique » par une « Étendu » équivalente (vu pour C2, R1, R3) : cela ajoute des frais pour rien.
- Les lignes « Unconfirmed » doivent être confirmées une par une, sinon elles ne sont pas posées.

## Repères de broche 1 (sérigraphie)

Depuis le 16/12/2026, chaque composant polarisé a un **point plein sérigraphié à côté de sa broche 1** : D1, D2, U2, U3, U5, Q1, Q2, Q3 (point en haut à gauche) et U6 (point en haut à droite, empreinte tournée de 270°). Le « + » de C3 est inchangé. JLCPCB avait demandé une confirmation pour U5 et U6 faute de repère : ces points lèvent le doute.

Le lot commandé le 15/12/2026 n'a pas encore ces points ; ses placements ont été confirmés à JLCPCB sur leur image 2D.

## Rotations dans le fichier CPL

Les modèles 3D de LCSC n'ont pas tous la même orientation de référence que les empreintes KiCad. Corrections appliquées d'après l'aperçu 3D de JLCPCB :

| Repère | Boîtier | Rotation KiCad | Rotation CPL |
|---|---|---|---|
| D1, D2 | SOT-23 (BAT54C/A hongjiacheng) | 0 | 270 |
| Q1, Q2, Q3 | SOT-23 | 0 | 180 |
| U2 | SOT-89-3 | 0 | 180 |
| U5 | SOT-23-6 | 0 | 270 |
| U6 | SC-70-6 | 270 | 180 |
| U3 | SMDIP-4 (LTV-814S) | 0 | 270 (**à confirmer** sur l'aperçu 3D) |

Dans l'aperçu, le point rose (broche 1 de la pièce) doit tomber sur la broche 1 de l'empreinte : en haut à gauche pour les SOT-23, SOT-89 et SOT-23-6 ; en haut à droite pour U6.
Si on change de référence LCSC (autre fabricant), il faut revérifier : deux SOT-23 de fabricants différents peuvent demander des rotations différentes (c'est le cas ici entre D1/D2 et Q1–Q3).
