# Analyse du projet electrocodeur/linky et pistes d'amélioration

> Note de départ du projet (01/12/2026). Elle porte sur le projet d'origine (Wemos D1 mini Pro, ESP8266). La version actuelle (ESP32-C3, PCB rév. 2.2) en découle : voir le [README](../README.md) et le [journal des tests](06-tests-rev2.md).

Dépôt analysé : https://github.com/electrocodeur/linky (4 firmwares `.ino`, YAML Home Assistant, PCB EasyEDA rév. 1.0 du 26/08/2026).

## Résumé du fonctionnement

- **Alimentation** : prise directement sur la TIC (bornes I1/A, 6 V eff. à 50 kHz, ~130 mW garantis par Enedis). Un pont de diodes BAT54 alimente un régulateur LDO **MCP1702-5.0**. Derrière, 4 condensateurs lithium-ion **LIC0820 (25 F / 3,8 V)** et un Wemos D1 mini Pro.
- **Signal** : optocoupleur PC814 (entrée AC, adapté à la porteuse 50 kHz), suivi d'un MOSFET BS170 en inverseur, vers la broche RX.
- **Firmware** : réveil toutes les ~60 s par deep sleep (D0 relié à RST). Le module mesure la tension des condensateurs (A0), lit une trame TIC puis se connecte au Wi-Fi et publie ~20 topics MQTT `winky/linky/...` en mode *retained*.
- Il existe **4 versions du code** : Historique ou Standard, combiné à Base ou HC/HP.

C'est une bonne base : l'alimentation par la TIC sans fil USB, le stockage dans des LIC, le sommeil adaptatif selon la tension et la puissance d'émission réduite sont de vrais choix d'ingénierie.

---

## Critiques matérielles (par ordre d'importance)

### 1. Les LIC 3,8 V sont branchés sur un rail régulé à 5 V ⚠️
Le LDO est un MCP1702-**5.0**, et les condensateurs LIC0820Q3R8256 sont spécifiés à **3,8 V maximum**. Pendant que l'ESP dort, le bilan énergétique est excédentaire (environ 7,8 J reçus par minute pour 1 à 2 J consommés). La tension monte donc jusqu'à ce que le LDO régule, c'est-à-dire potentiellement 5 V. Un LIC surchargé vieillit vite et peut gonfler.
Il existe aussi un deuxième chemin de surcharge : l'USB du Wemos (5 V → diode → broche 5V → interrupteur U1 → rail des LIC) si l'interrupteur est fermé pendant la programmation.

**Vérification immédiate** : regarder l'historique de `tension_debut` dans Home Assistant. Si elle dépasse ~3,8 V, les LIC sont en surcharge.
**Correction** : passer à un **MCP1702-3.6** (ou 3.3), ou ajouter un limiteur. Il faut aussi documenter qu'il faut ouvrir U1 avant de brancher l'USB.

### 2. Rien n'empêche l'ESP de démarrer quand les condensateurs sont presque vides
À la première mise sous tension, ou après une décharge, l'ESP démarre avec la radio active : calibration RF d'environ 200 ms et pics à plus de 100 mA. La tension s'effondre, l'ESP subit un *brown-out* et redémarre, en boucle.
- Côté logiciel : radio coupée au démarrage.
- En option matérielle : un superviseur de tension à drain ouvert (seuil ~3,3 V) sur RST.
- Relier D0 → RST par une **résistance de 470 Ω à 1 kΩ** (ou une diode Schottky) plutôt que par un cavalier direct.

### 3. L'optocoupleur doit être validé à 9600 bauds
Le PC814 avec 10 kΩ en charge d'émetteur (R2) est lent. C'est même ce qui « lisse » la porteuse 50 kHz. À 1200 bauds (bit de 833 µs) aucun problème. À 9600 bauds (bit de 104 µs), c'est à vérifier à l'oscilloscope. *(Confirmé depuis par simulation et par le fork TICMeter de Bastien1307 : corrigé en rév. 2.2.)*

### 4. Divers
- Les cavaliers H1 (D0–RST) et H2 (TIC–RX) ainsi que l'interrupteur U1 ne sont pas documentés dans le README.
- Pour un produit vendu, un module ESP-12 ou ESP32-C3 soudé directement consommerait moins en veille et serait moins cher qu'un Wemos D1 mini Pro.
- Le rapport 5,28 du pont A0 dépend des tolérances des résistances : il faut un étalonnage par carte.

---

## Critiques logicielles

1. **Quatre copies d'environ 340 lignes** qui ont divergé : toute correction doit être faite quatre fois.
2. **Identifiants Wi-Fi/MQTT écrits en dur** : il faut recompiler pour chaque installation.
3. **Radio allumée pendant toute la lecture TIC** (jusqu'à 5 s) : principale source de consommation évitable.
4. **Les installations solaires ne publient plus en journée** : `if (PAPP <= 0) deepSleep(25 s)`. En mode standard, SINSTS vaut 0 dès qu'on injecte.
5. Version historique : `strncpy` sur des zones qui se chevauchent est un **comportement indéfini** (c'est `memmove` qu'il faut). La limite `maxFrameLen = 280` est proche de la longueur d'une trame triphasée.
6. `teleInfoReceived` n'est jamais testé : la non-publication d'un index partiel repose sur l'ordre des étiquettes.
7. **Pas de MQTT Discovery** : 200 à 300 lignes de YAML à copier, des `unique_id` fixes et un préfixe `winky/linky` qui porte le nom d'un produit commercial.
8. Environ 20 publications MQTT séparées à chaque cycle, alors qu'un seul JSON suffit.
9. Tempo, EJP, triphasé et production (EAIT/SINSTI) ne sont pas gérés.
10. Les automations contiennent des services de notification personnels.
11. Pas de mise à jour à distance (OTA), pas de logs de debug.
12. Boucles `delay(1000)` dans la connexion Wi-Fi.
13. « Partagé librement » n'est pas une licence : choisir MIT/GPL pour le code et CERN-OHL pour le PCB.

---

## Un firmware unique multi-mode avec choix sur une page web : oui

Les deux modes TIC ne diffèrent que par :
- la vitesse : 1200 ou 9600 bauds, en 7E1 dans les deux cas ;
- le séparateur : espace ou tabulation ;
- la méthode de checksum ;
- les étiquettes : ADCO/PAPP/HCHC… ou ADSC/SINSTS/EASFxx.

Un seul décodeur peut donc tout gérer. Le mode se déduit de chaque ligne et la vitesse se **détecte automatiquement** : à la mauvaise vitesse, aucun checksum ne passe. La page web propose quand même *Automatique / Historique / Standard*.

## Couper le Wi-Fi au démarrage : oui, et c'est le plus gros gain

Sur ESP8266, la radio est calibrée par le SDK avant `setup()` : il faut un cycle en deux temps (`WAKE_RF_DISABLED`, puis réveil radio pour l'envoi). Sur **ESP32-C3**, la radio ne démarre que quand le programme lance le Wi-Fi : c'est l'une des raisons du passage à l'ESP32-C3.

Ordre de grandeur par cycle : environ 0,3 A·s → environ 0,1 A·s, soit **2 à 3 fois moins d'énergie**.
