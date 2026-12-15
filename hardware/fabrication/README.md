# Fabrication JLCPCB (rév. 2.2)

- `linky-rev2.2-gerbers.zip` : gerbers et perçages.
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
| U5 | TLV3012BIDBVR | C20345924 | Étendu | indispensable (UVLO) |
| U6 | LM66100DCKR | C2869734 | Étendu | |

## R7 : 10 MΩ au lieu de 9,53 MΩ

| R7 | Démarrage | Arrêt |
|---|---|---|
| 9,53 MΩ (calcul d'origine) | 3,99 V | 3,30 V |
| 10 MΩ (retenue) | 3,97 V | 3,31 V |

Simulation `simulations/t2_alim.py` avec les tolérances à 1 % : marche 3,89–4,08 V, arrêt 3,23–3,38 V, hystérésis minimale 0,64 V. Aucun effet sur le fonctionnement.

## À souder soi-même (non posés par JLCPCB)

- C3 : supercondensateur 1,5 F / 5,5 V (CDE DGH155Q5R5 chez Mouser, ou CAP-XX HY25R58E22V155RN) ;
- U3 : optocoupleur à entrée alternative en DIP-4 traversant. Le Sharp PC814A est arrêté. Chez Mouser : **Vishay SFH620A-2** (782-SFH620A-2, CTR 63–200 %, en stock), ou Lite-On LTV-814-A (859-LTV-814-A, souvent en rupture), ou Lite-On LTV-814 (859-LTV-814, CTR 20–300 %, dépannage). Ne pas prendre les versions CMS (suffixes S, HS, X007…) ;
- J1 : bornier 3 points au pas de 5 mm ;
- J2, J3 : barrettes femelles 1 × 8 au pas de 2,54 mm ;
- la carte LOLIN C3 Mini v2.1.

## Pièges vus dans l'outil BOM de JLCPCB

- L'outil propose parfois une **5 %** pour une valeur demandée à 1 % (vu pour R5 : RTT03205JTP). Vérifier la colonne tolérance.
- Il remplace parfois une pièce « Basique » par une « Étendu » équivalente (vu pour C2, R1, R3) : cela ajoute des frais pour rien.
- Les lignes « Unconfirmed » doivent être confirmées une par une, sinon elles ne sont pas posées.

## Rotations dans le fichier CPL

Les modèles 3D de LCSC n'ont pas tous la même orientation de référence que les empreintes KiCad. Corrections appliquées d'après l'aperçu 3D de JLCPCB :

| Repère | Boîtier | Rotation KiCad | Rotation CPL |
|---|---|---|---|
| D1, D2 | SOT-23 (BAT54C/A hongjiacheng) | 0 | 270 |
| Q1, Q2, Q3 | SOT-23 | 0 | 180 |
| U2 | SOT-89-3 | 0 | 180 |
| U5 | SOT-23-6 | 0 | 270 |
| U6 | SC-70-6 | 270 | 180 |

Dans l'aperçu, le point rose (broche 1 de la pièce) doit tomber sur la broche 1 de l'empreinte : en haut à gauche pour les SOT-23, SOT-89 et SOT-23-6 ; en haut à droite pour U6.
Si on change de référence LCSC (autre fabricant), il faut revérifier : deux SOT-23 de fabricants différents peuvent demander des rotations différentes (c'est le cas ici entre D1/D2 et Q1–Q3).
