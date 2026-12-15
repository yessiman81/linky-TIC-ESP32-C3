# PCB rév. 2 : module Linky TIC sur LOLIN C3 Mini (cahier des charges)

> **Valeurs à jour (rév. 2.2)** : ce document est le cahier des charges initial de la rév. 2. Depuis :
> - **U6 LM66100** ajouté entre Q3 et la broche 5V (anti-retour USB, rév. 2.1) ;
> - **U3 PC814A, R1 = 680 Ω, R2 = 4,7 kΩ** (réception 9600 bauds, rév. 2.2) ;
> - Q1 = **2N7002** ; mesure de tension sur **GPIO3** (J2-7) ;
> - repères KiCad : C3 = supercondensateur, C2 = 1 µF, C4 = 4,7 µF, C5 = 10 nF, C6 = 100 nF.
>
> La référence est le projet KiCad de [`hardware/kicad`](../hardware/kicad) et le [journal des tests](06-tests-rev2.md).

## Ce qui change par rapport à la rév. 1

| Rév. 1 (D1 mini Pro) | Rév. 2 (LOLIN C3 Mini v2.1) | Pourquoi |
|---|---|---|
| Empreinte D1 mini Pro | **Empreinte D1 mini (2 × 8 broches)** | La C3 Mini est compatible avec les shields D1 mini |
| H1, cavalier D0–RST | **Supprimé** | L'ESP32-C3 se réveille seul du deep sleep |
| H2, cavalier TIC–RX | **Supprimé** | Programmation par l'USB natif |
| U1, interrupteur | **Remplacé par la coupure basse tension (UVLO)** | Démarrage automatique |
| 4 LIC 3,8 V | **1 supercondensateur 5,5 V / 1,5 F** (CAP-XX HY25R58E22V155RN ou CDE DGH155Q5R5) | Compatible avec le rail 5 V, pas de tension minimale, −40/+85 °C |
| R4 220 kΩ vers A0 | **Pont 1 MΩ / 470 kΩ + 100 nF vers GPIO3** | La C3 Mini n'a pas de pont interne ; ADC ≈ 2,5 V max |
| Pas de condensateur en sortie du LDO | **+ 4,7 µF céramique** | Stabilité du régulateur |
| Pas de protection | **+ TVS bidirectionnelle 20 V sur A–I1** | Décharges électrostatiques |
| MCP1702-5.0 (13,2 V max en entrée) | **HT7550-1 (entrée 24 V, Iq 2,5 µA, SOT-89)** | La TIC monte à 13 Vrms à vide (≈ 18 V crête redressés) |

## Schéma (liste des connexions)

### Entrée TIC et alimentation
- J1, bornier 3 pôles au pas de 5,00 mm : 1 = I1, 2 = I2, 3 = A. **Sérigraphie « I1 I2 A ».**
- D3 : TVS bidirectionnelle **20 V** (SMAJ20CA) entre A et I1. Une 12 V conduirait en permanence (18,4 V crête à vide).
- D1/D2 : pont BAT54C + BAT54A sur A / I1 → VRECT et GND.
- C1 100 nF + C2 1 µF : VRECT → GND, **25 V minimum**.
- U2 : **HT7550-1** (SOT-89 : 1 GND, 2 VIN, 3 VOUT), VIN = VRECT, VOUT = **VCAP**.
- C4 : 4,7 µF / 10 V céramique, VCAP → GND, au plus près de U2.
- C3 : supercondensateur 5,5 V / 1,5 F, **+** sur VCAP.

### Coupure basse tension (démarrage automatique)
- U5 : **TLV3012B** (SOT-23-6 : 1 OUT, 2 V−, 3 IN+, 4 IN−, 5 REF, 6 V+) : V+ = VCAP, IN− = REF, IN+ = SENSE, OUT = UVLO_EN.
- R5 2,00 MΩ : VCAP → SENSE. R6 1,00 MΩ : SENSE → GND. R7 10 MΩ (9,53 MΩ à l’origine, introuvable chez JLCPCB) : UVLO_EN → SENSE. C5 10 nF : SENSE → GND.
- Q2 **BSS138** : grille = UVLO_EN, source = GND, drain = GATE_P. R8 1 MΩ : VCAP → GATE_P.
- Q3 **AO3401A** : source = VCAP, grille = GATE_P, drain = VSW.
- U6 **LM66100** (rév. 2.1) : VIN = VSW, VOUT = 5V_C3 (broche 5V de la C3 Mini), CE relié à VOUT, GND/N.C./ST à la masse.
- Seuils : marche 3,97 V, arrêt 3,31 V (3,99 / 3,30 V avec 9,53 MΩ).

### Signal TIC
- U3 PC814A : LED tête-bêche entre I1 et I2 via R1 (680 Ω).
- Émetteur → R2 (4,7 kΩ) → GND ; collecteur → 3V3.
- Q1 2N7002 : grille = émetteur de U3 ; drain → **RX de la C3 Mini (GPIO20)** ; R3 10 kΩ du drain vers 3V3.

### Mesure de la tension
- R9 1,00 MΩ : VCAP → ADC_V. R10 470 kΩ : ADC_V → GND. C6 100 nF : ADC_V → GND.
- ADC_V → J2-7 = **GPIO3** de la C3 Mini v2.1. Rapport = 3,128 ; 5,0 V donne 1,60 V sur l'ADC.

## Implantation et routage
1. **Antenne** : aucun cuivre sous l'antenne de la C3 Mini (x ≥ 51 mm), sur les deux couches.
2. Supercondensateur et C4 près de Q3 et de la broche 5V (pics Wi-Fi ≈ 300 mA).
3. Résistances de l'UVLO (MΩ) : pistes courtes, loin des pistes TIC à 50 kHz.
4. Plan de masse avec vias de couture.
5. Sérigraphie : I1 / I2 / A, polarité du supercondensateur, nom, version, date, flèche antenne.
6. Points de test : VCAP, 5V_C3, 3V3, RX_TIC, GND.

## Variante retenue : supercondensateur sur le dessus
- Le condensateur est **couché sous la C3 Mini**, entre les deux barrettes (22 × 17 mm sur 20,3 mm de largeur libre), pattes pliées côté USB.
- Avec des barrettes femelles de 8,5 mm, il reste environ 2,5 mm de jeu ; avec des barrettes de 11 mm, environ 5 mm.
- Carte de 58 × 30 mm ; zone interdite au cuivre pour l'antenne de x = 51 à 58 mm.

## À valider sur la première série
- Le courant de charge réellement fourni par la TIC et la tension maximale atteinte la nuit.
- Les seuils UVLO, au multimètre avec une alimentation de labo.
- La réception TIC à 9600 bauds (capteur « retard du démodulateur » dans HA).
- La portée Wi-Fi à l'emplacement du compteur (8,5 dBm par défaut).
