# Module Linky TIC → MQTT → Home Assistant (ESP32-C3)

Ce wiki explique tout le système : le principe, l'électronique, l'alimentation par le compteur, la lecture de la téléinformation, le firmware, l'installation, Home Assistant, la fabrication du PCB et les tests.

> **État du projet (décembre 2026)** : PCB rév. 2.3 routé et vérifié, firmware 2.2.0-c3 compilé et testé sur PC (décodeur, récepteur logiciel, simulations). **Pas encore validé sur une carte réelle.** Les valeurs de consommation sont des estimations à confirmer par la mesure.

---

## Sommaire

1. [Principe général](#1-principe-général)
2. [La téléinformation client (TIC) du Linky](#2-la-téléinformation-client-tic-du-linky)
3. [Matériel : vue d'ensemble](#3-matériel--vue-densemble)
4. [Alimentation par la TIC](#4-alimentation-par-la-tic)
5. [Réception du signal TIC](#5-réception-du-signal-tic)
6. [Firmware](#6-firmware)
7. [Pages web du module](#7-pages-web-du-module)
8. [MQTT et Home Assistant](#8-mqtt-et-home-assistant)
9. [Installation pas à pas](#9-installation-pas-à-pas)
10. [Fabrication du PCB](#10-fabrication-du-pcb)
11. [Tests et simulations](#11-tests-et-simulations)
12. [Dépannage](#12-dépannage)
13. [Évolutions prévues](#13-évolutions-prévues)
14. [Crédits](#14-crédits)

---

## 1. Principe général

Le module se branche directement sur le bornier TIC du compteur Linky (bornes **I1, I2, A**). Il n'a **besoin d'aucune alimentation externe** : il prend son énergie sur la TIC elle-même, la stocke dans un supercondensateur, lit les trames du compteur et les envoie en Wi-Fi à un serveur MQTT. Home Assistant crée automatiquement tous les capteurs (MQTT Discovery).

```mermaid
flowchart LR
    L[Compteur Linky<br/>bornes I1 I2 A] -->|A–I1 : alimentation 50 kHz| P[Pont BAT54 + HT7550-1<br/>5,0 V]
    P --> S[Supercondensateur<br/>1,5 F / 5,5 V]
    S --> U[Coupure basse tension<br/>TLV3012B + AO3401A]
    U --> D[LM66100<br/>anti-retour USB]
    D --> C3[LOLIN C3 Mini<br/>ESP32-C3]
    L -->|I1–I2 : données| O[Optocoupleur PC814A<br/>+ 2N7002]
    O -->|GPIO20| C3
    C3 -->|Wi-Fi| M[Serveur MQTT]
    M --> HA[Home Assistant]
```

Deux modes de fonctionnement :

| Mode | Alimentation | Rythme d'envoi | Usage |
|---|---|---|---|
| **TIC seule** (par défaut) | énergie prise sur le compteur | toutes les 20 à 3600 s (60 s par défaut) | installation sans fil d'alimentation |
| **USB permanent** | chargeur USB 5 V sur la C3 Mini | à chaque changement, au plus toutes les 5 s, au moins toutes les 120 s | suivi quasi temps réel |

En mode USB, si l'USB disparaît, le module bascule tout seul sur l'énergie de la TIC, sans coupure.

---

## 2. La téléinformation client (TIC) du Linky

Le bornier TIC du Linky a trois bornes :
- **A – I1** : alimentation, signal sinusoïdal à **50 kHz**, environ 6 Vrms en charge (jusqu'à 13 Vrms à vide), **130 mW minimum** garantis par Enedis, soit environ **20 mA** utilisables.
- **I1 – I2** : données, porteuse 50 kHz modulée en tout ou rien (porteuse présente = bit 0).

Deux modes de TIC existent (fixés par Enedis, modifiables sur demande auprès du fournisseur) :

| | Historique | Standard |
|---|---|---|
| Débit | 1200 bauds, 7E1 | 9600 bauds, 7E1 |
| Séparateur | espace | tabulation |
| Étiquettes | ADCO, PAPP, HCHC, BBRHCJB… | ADSC, SINSTS, EASF01…, horodatage |
| Durée d'une trame | ≈ 1,3 s (mono) à ≈ 3 s (triphasé) | ≈ 0,7 à 1,2 s |

Le firmware **détecte le mode automatiquement** : à la mauvaise vitesse, aucune somme de contrôle ne passe. Le mode peut aussi être imposé dans la page de configuration.

### Étiquettes décodées

**Toutes** les étiquettes des spécifications Enedis sont gérées :
- **historique** (Enedis-NOI-CPT_02E) : Base, HC/HP (+ HHPHC), EJP (+ PEJP), Tempo (6 index, DEMAIN), IINST et IMAX (mono et par phase), ADPS, PMAX, PPOT, et les **trames courtes de dépassement** du triphasé (ADIR1-3) ;
- **standard** (Enedis-NOI-CPT_54E) : DATE, VTIC, PRM, EASF01-10, EASD01-04, EAIT, ERQ1-4, IRMS/URMS par phase, SINSTS + par phase, SMAXSN + par phase et de la veille, SINSTI, SMAXIN, CCASN, CCAIN, UMOY, **STGE décodé**, RELAIS, NTARF, NJOURF, NJOURF+1, PJOURF+1, PPOINTE, MSG1, MSG2 ;
- toute autre étiquette (MOTDETAT, DPM1-3, FPM1-3, étiquettes futures) est conservée et affichée telle quelle.

Une trame n'est acceptée que si **toutes** ses lignes ont une somme de contrôle valide, **aucune erreur de parité** et des champs numériques composés uniquement de chiffres.

---

## 3. Matériel : vue d'ensemble

![PCB rév. 2.3 avec ses composants (aperçu 3D JLCPCB)](https://github.com/yessiman81/linky-TIC-ESP32-C3/raw/main/docs/images/pcb-rev2.3-jlcpcb.jpg)

- Carte de **58 × 30 mm**, 2 couches, pour une **LOLIN C3 Mini v2.1** montée sur barrettes femelles.
- Le supercondensateur est **couché sous la C3 Mini**, entre les barrettes.
- Zone sans cuivre sous l'antenne de la C3 Mini (x ≥ 51 mm).
- Projet KiCad complet dans [`hardware/kicad`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/hardware/kicad).

### Nomenclature principale (rév. 2.3)

| Repère | Composant | Rôle |
|---|---|---|
| J1 | Bornier 3 pôles, pas de 5 mm | I1 / I2 / A |
| D3 | SMAJ20CA | Protection contre les décharges électrostatiques (A–I1) |
| D1, D2 | BAT54C + BAT54A | Pont redresseur |
| C1, C2 | 100 nF + 1 µF, 25 V | Filtrage de l'entrée redressée |
| U2 | HT7550-1 (SOT-89) | Régulateur 5,0 V, entrée jusqu'à 24 V, 2,5 µA |
| C4 | 4,7 µF 10 V | Stabilité du régulateur |
| C3 | CAP-XX HY25R58E22V155RN ou CDE DGH155Q5R5 (1,5 F / 5,5 V) | Réserve d'énergie |
| U5 | TLV3012B | Comparateur + référence 1,242 V (coupure basse tension) |
| R5, R6, R7 | 2,00 M / 1,00 M / 10 M (1 %) | Seuils 3,97 V / 3,31 V |
| Q2, Q3 | BSS138, AO3401A | Interrupteur d'alimentation de la C3 Mini |
| U6 | LM66100 (SC-70-6) | Idéal-diode : l'USB ne recharge pas le supercondensateur |
| U3 | LTV-814S-TA1-A (CMS, posé par JLCPCB ; équivalent du PC814A) | Optocoupleur à entrée alternative |
| R1, R2, R3 | 680 Ω / 4,7 kΩ / 10 kΩ | Réception TIC |
| Q1 | 2N7002 | Remise en forme du signal vers GPIO20 |
| R9, R10, C6 | 1 M / 470 k / 100 nF | Mesure de la tension du supercondensateur (GPIO3) |

Nomenclature complète : [`hardware/kicad/BOM_linky-rev2.csv`](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/hardware/kicad/BOM_linky-rev2.csv).

### Brochage de la LOLIN C3 Mini v2.1 utilisé

| Barrette | Broche | Signal |
|---|---|---|
| J3-1 | VBUS (5V) | 5V_C3 (sortie de U6) |
| J3-2 | GND | masse |
| J3-7 | RX = GPIO20 | signal TIC |
| J2-1 | 3V3 | alimentation de l'étage de réception |
| J2-7 | GPIO3 (ADC1_CH3) | mesure de la tension du supercondensateur |

---

## 4. Alimentation par la TIC

### Le problème à résoudre

La TIC ne fournit qu'environ 20 mA, alors qu'un ESP32-C3 en émission Wi-Fi tire jusqu'à environ 300 mA. Le module accumule donc l'énergie dans un supercondensateur et ne réveille l'ESP que brièvement.

### La chaîne d'alimentation

1. **Pont BAT54** : redresse le 50 kHz de A–I1.
2. **HT7550-1** : régule à 5,0 V. Il accepte 24 V en entrée, nécessaire car la TIC monte à environ 18 V crête quand le supercondensateur est plein (l'ancien MCP1702 ne tenait que 13,2 V).
3. **Supercondensateur 1,5 F / 5,5 V** : pas de tension minimale, il peut se vider complètement sans dommage ; −40 à +85 °C.
4. **Coupure basse tension (UVLO)** : le TLV3012B ne branche la C3 Mini qu'à **3,99 V** et la débranche à **3,30 V**. Sans ce circuit, l'ESP essaierait de démarrer trop tôt, resterait à moitié allumé et le condensateur ne se chargerait jamais (c'est pourquoi le projet d'origine demandait un interrupteur et 10 minutes d'attente).
   - `Von = 1,242 × (1 + R5 / (R6 ∥ R7))`
   - `Voff = 1,242 × (1 + (R5 ∥ R7) / R6)`
5. **LM66100 (idéal-diode)** : la broche 5V de la C3 Mini est reliée directement au VBUS de l'USB. Sans U6, brancher l'USB rechargerait le supercondensateur sans limitation à travers la diode interne de Q3. U6 bloque ce retour.

### Bilan énergétique (estimations)

| Phase d'un réveil | Courant | Durée |
|---|---|---|
| Démarrage après deep sleep | ≈ 25 mA | ≈ 0,25 s |
| Lecture TIC, radio coupée | ≈ 20 mA | 1,5 s (standard) / 3 s (historique) |
| Connexion Wi-Fi rapide (canal + BSSID mémorisés, IP fixe) | ≈ 90 mA | ≈ 0,6 s (1,5 s en DHCP) |
| MQTT + publication | ≈ 90 mA | ≈ 0,4 s |

- Courant moyen avec une période de 20 s : environ **6 à 12 mA**, sous les 20 mA garantis.
- **Première mise en service** : environ **4 minutes** de charge avant le premier envoi.
- Le firmware protège la réserve : il ne démarre un cycle qu'au-dessus de **3,60 V**, abandonne le Wi-Fi sous **3,50 V** et espace ses réveils si la tension baisse.

Détails : [bilan de consommation](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/docs/05-bilan-consommation.md) et [choix du stockage](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/docs/07-choix-stockage-energie.md).

---

## 5. Réception du signal TIC

### L'étage d'entrée

- **PC814A** : optocoupleur à LED tête-bêche, qui s'allume sur les deux alternances de la porteuse 50 kHz. R1 = 680 Ω (impédance vue par la TIC ≈ 850 Ω, dans la plage 500–2000 Ω demandée par Enedis).
- La lenteur du phototransistor « lisse » la porteuse : on obtient directement les bits.
- **2N7002** : remet le signal en forme vers GPIO20 (porteuse présente → niveau bas = bit 0).

### Le problème du mode standard (9600 bauds)

Le phototransistor relâche **en retard** : chaque niveau haut arrive raccourci de 30 à 80 µs et le niveau bas suivant rallongé d'autant. À 1200 bauds (833 µs par bit) c'est sans importance. À 9600 bauds (104 µs par bit), l'UART, qui échantillonne au milieu du bit, lit certains 1 comme des 0.

Deux corrections combinées (rév. 2.2) :
1. **Matériel** : PC814A (rang A, gain plus homogène), R1 = 680 Ω, R2 = 4,7 kΩ → retard plus faible.
2. **Récepteur logiciel autocalibré** ([`softrx.h`](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/firmware/linky-c3/softrx.h)), d'après le fork TICMeter de Bastien1307 :
   - chaque front sur GPIO20 est horodaté sous interruption (en IRAM, `esp_timer`) ;
   - au début de chaque lecture, 600 paliers sont analysés et le retard (0 à 80 µs) qui place le plus de paliers sur un nombre entier de bits est retenu ;
   - les paliers sont corrigés, arrondis en bits, puis reconstruits en octets 7E1 ;
   - parasites de moins de 12 µs ignorés.

En simulation : montage d'origine + UART **67 %** des cas sans erreur ; rév. 2.2 + récepteur logiciel **100 %**. Le mode historique reste lu par l'UART matériel.

Le retard mesuré est publié dans Home Assistant (« Retard du démodulateur ») : c'est un test gratuit de chaque carte fabriquée.

---

## 6. Firmware

Code : [`firmware/linky-c3`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/firmware/linky-c3).

| Fichier | Rôle |
|---|---|
| `linky-c3.ino` | Programme principal : cycles, Wi-Fi, MQTT, Discovery, pages web, mode USB |
| `tic_parser.h` | Décodeur TIC historique + standard, toutes étiquettes, validation stricte |
| `softrx.h` | Récepteur logiciel autocalibré (9600 bauds) |

### Compilation

- **Arduino IDE** ou arduino-cli, cœur **arduino-esp32 3.x ou 4.x**.
- Carte : **LOLIN C3 Mini**, option **« USB CDC On Boot : Enabled »**.
- Bibliothèque : **PubSubClient** (Nick O'Leary) ≥ 2.8.
- Programmation par l'USB-C de la C3 Mini.
- Le firmware fait environ **1,2 Mo** : il tient dans le schéma de partition par défaut (1,25 Mo par application, environ 93 % utilisés). En cas de dépassement après modification, choisir **« Minimal SPIFFS (1.9MB APP with OTA) »**.

### Cycle en mode TIC seule

```mermaid
sequenceDiagram
    participant ESP as ESP32-C3
    participant TIC as Linky
    participant MQTT as Serveur MQTT
    Note over ESP: réveil (minuterie deep sleep)
    ESP->>ESP: mesure de la tension (GPIO3)
    alt tension < 3,60 V
        ESP->>ESP: deep sleep prolongé (15 à 180 s)
    else
        ESP->>TIC: lecture d'une trame, radio coupée
        ESP->>MQTT: Wi-Fi rapide + JSON d'état (+ Discovery si besoin)
        ESP->>ESP: deep sleep jusqu'à la fin de la période
    end
```

- Lecture TIC **radio coupée** à 80 MHz, puis Wi-Fi dans le même réveil (sur ESP32-C3, la radio ne démarre que quand le programme lance le Wi-Fi).
- **Wi-Fi rapide** : canal et BSSID mémorisés en mémoire RTC, IP fixe en option.
- Puissance d'émission réduite par défaut (**8,5 dBm**), réglable.
- Configuration en mémoire NVS : une mise à jour du firmware conserve les réglages.

### Mode USB permanent

- Activé par la case « Alimentation USB 5 V permanente » de la page de configuration.
- L'ESP reste éveillé (Wi-Fi en modem-sleep), lit la TIC en continu et publie **à chaque changement des données**, au plus toutes les **5 s** (réglable 3–120 s) et au moins toutes les **120 s** (réglable 5–120 s).
- Si la tension du supercondensateur passe sous 4,3 V, c'est que l'USB ne fournit rien : retour automatique aux cycles, nouvel essai du mode USB toutes les 10 minutes.
- Le topic `<préfixe>/alim` vaut `usb` ou `tic`.

---

## 7. Pages web du module

| Adresse | Contenu |
|---|---|
| `/` | **Lecture** : toutes les données du compteur, rafraîchies toutes les 3 s |
| `/config` | **Configuration** |
| `/update` | Mise à jour du firmware (fichier `.bin`) |
| `/donnees.json` | Données brutes de la page de lecture |

![Page de lecture](https://github.com/yessiman81/linky-TIC-ESP32-C3/raw/main/docs/images/page-lecture-standard.png)

### Quand les pages sont accessibles

- **Premier démarrage** (aucune configuration) : point d'accès Wi-Fi **`Linky-xxxxxx`**, mot de passe **`linkyconfig`**, portail captif sur la configuration.
- **Bouton BOOT** appuyé dans les 3 s qui suivent un RESET ou une mise sous tension (LED bleue) : point d'accès de configuration.
- **Bouton « Interface web (5 min) »** dans Home Assistant : pages servies 5 minutes sur le réseau local, adresse publiée dans `<préfixe>/web`. Le compteur est lu en continu pendant ces 5 minutes.
- **En mode USB** : en permanence, à l'adresse IP du module.

En mode TIC seule, le point d'accès consomme plus que ce que fournit la TIC : il s'arrête seul sous 3,40 V (environ 30 s sans USB). **Configurez avec l'USB branché.**

### Page de lecture

Rubriques : Puissances, Intensités et tensions (par phase en triphasé), Index (index fournisseur nommés automatiquement, ex. « Index fournisseur 01 (HEURES CREUSES) »), Production, Énergie réactive, Tarif et calendrier, État du compteur (registre STGE décodé : contact sec, organe de coupure, surtension, dépassement…), Messages, Autres étiquettes, Diagnostic.

Les codes du mode historique sont traduits (`BBR(` → Tempo, `HPJB` → Heures pleines jour bleu…).

### Page de configuration

![Page de configuration](https://github.com/yessiman81/linky-TIC-ESP32-C3/raw/main/docs/images/page-configuration.png)

- **Wi-Fi** : réseau (liste des réseaux détectés), mot de passe, IP fixe, puissance d'émission.
- **MQTT** : serveur, port, utilisateur, mot de passe, préfixe des topics (`winky/linky` par défaut, compatible avec les YAML d'origine), anciens topics en option.
- **Compteur et matériel** : mode TIC (automatique / historique / standard), période d'envoi sur la TIC (20–3600 s), mode USB et ses deux intervalles, récepteur logiciel et retard imposé, signal inversé, broches, rapport du pont de mesure.

Aperçus à ouvrir dans un navigateur, sans module : [`firmware/apercu`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/firmware/apercu).

---

## 8. MQTT et Home Assistant

### Topics

| Topic | Contenu |
|---|---|
| `<préfixe>/state` | JSON d'état complet (*retained*) |
| `<préfixe>/cmd` | commandes : `web`, `redetect` (*retained*, lues au réveil suivant) |
| `<préfixe>/web` | adresse de l'interface web quand elle est ouverte |
| `<préfixe>/alim` | `usb` ou `tic` |
| `<préfixe>/tension_debut`, `tension_fin` | tension du supercondensateur au réveil et en fin de cycle |
| `<préfixe>/...` | anciens topics séparés (option « topics legacy »), compatibles avec les YAML d'origine |

### Discovery

Les capteurs sont créés automatiquement sous l'appareil **« Linky »** (`homeassistant/sensor/linky_<id>/…/config`). Seuls les capteurs des étiquettes réellement transmises par votre compteur apparaissent :
- puissances (totale et par phase), puissances max du jour et de la veille, injection ;
- intensités et tensions (par phase en triphasé), tensions moyennes, dépassements ;
- **index** en `total_increasing` (utilisables dans le tableau **Énergie** de Home Assistant), index distributeur, énergie réactive ;
- période tarifaire, option, couleurs Tempo, préavis EJP, relais, PRM, message, registre de statuts ;
- **diagnostic** : tension d'alimentation, signal Wi-Fi, mode TIC, lignes TIC correctes / rejetées, retard du démodulateur, qualité de calibration, erreurs de parité.

Deux boutons : **« Interface web (5 min) »** et **« Redétecter le mode TIC »**.

La date du compteur n'est pas publiée dans le JSON : elle change à chaque trame et déclencherait un envoi permanent en mode USB.

---

## 9. Installation pas à pas

1. **Fabriquer ou commander le PCB** (voir [section 10](#10-fabrication-du-pcb)) et souder les composants.
2. **Flasher la C3 Mini hors de la carte** (ou carte non branchée au compteur) par l'USB-C.
3. **Configurer** : au premier démarrage, se connecter au point d'accès `Linky-xxxxxx` (mot de passe `linkyconfig`), puis renseigner le Wi-Fi et le MQTT. Garder l'USB branché pendant la configuration.
4. **Câbler au compteur** : **couper l'alimentation n'est pas nécessaire** (la TIC est une très basse tension), mais respecter l'ordre **I1, I2, A** sérigraphié sur la carte. Le bornier TIC se trouve sous le cache inférieur du Linky.
5. **Attendre environ 4 minutes** : le supercondensateur se charge, la coupure basse tension branche la C3 Mini à 3,99 V et le premier envoi part.
6. **Home Assistant** : l'appareil « Linky » apparaît dans l'intégration MQTT. Ajouter les index au tableau Énergie.
7. **Vérifier la réception** dans les capteurs de diagnostic : lignes rejetées proches de 0 ; en mode standard, retard du démodulateur entre 15 et 60 µs et qualité proche de 100 %.

> Changez le mot de passe par défaut du point d'accès (`AP_PASSWORD` dans le code) si le module est installé dans un lieu accessible.

---

## 10. Fabrication du PCB

Fichiers dans [`hardware/fabrication`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/hardware/fabrication) :
- `linky-rev2.3-gerbers.zip` : Gerber RS-274X + perçages Excellon ;
- `CPL_linky-rev2_JLCPCB.csv` : positions des composants CMS ;
- `BOM_linky-rev2_JLCPCB.csv` : nomenclature (colonne LCSC à compléter).

![Aperçu des Gerber](https://github.com/yessiman81/linky-TIC-ESP32-C3/raw/main/docs/images/apercu-gerbers.png)

**Avant de commander** :
1. Ouvrir `hardware/kicad/linky-rev2.kicad_pro` dans KiCad (8 ou plus récent).
2. Mettre à jour les empreintes depuis la bibliothèque (elles ont été approchées).
3. Ajouter un plan de masse sur la face arrière, le remplir (touche B) et lancer le DRC : les Gerber fournis n'ont pas de plan de masse coulé (GND routé en pistes).
4. **Regénérer les Gerber depuis KiCad** pour la commande finale.
5. Contrôler les rotations des CMS dans l'aperçu d'assemblage du fabricant.

Le PCB a été routé par un routeur automatique écrit pour le projet ([`hardware/generateur`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/hardware/generateur)) : 514 segments, 33 vias, isolement ≥ 0,2 mm, tous les réseaux connectés.

---

## 11. Tests et simulations

### Tests du firmware sur PC (`firmware/test`)

```bash
cd firmware/test
g++ -std=c++11 -I../linky-c3 test_parser.cpp -o t && ./t       # décodeur
g++ -std=c++11 -I../linky-c3 test_couverture.cpp -o t && ./t   # toutes les étiquettes, 6 configurations
g++ -std=c++11 -I../linky-c3 test_fuzz.cpp -o t && ./t         # 200 000 trames corrompues par cas
python3 gen_edges.py && g++ -std=c++11 -I../linky-c3 test_softrx.cpp -o t && ./t   # récepteur logiciel
```

Résultats : tous les tests passent ; **aucune valeur fausse publiée** pour les erreurs d'un bit ou d'un octet (0,03 % pour des rafales de plusieurs octets) ; aucune étiquette perdue dans les 6 configurations (historique Base, HC, EJP, triphasé Tempo ; standard HC, triphasé producteur).

### Simulations électroniques (`simulations`)

| Script | Contenu |
|---|---|
| `t1_statique.py` | Contrôles du schéma : netlist, ERC, brochages, tenues en tension et en puissance |
| `t2_alim.py` | Source TIC à 50 kHz, charge, coupure basse tension (Monte Carlo), cycles complets avec la logique du firmware |
| `t3_signal.py`, `t3b_balayage.py` | Réception TIC (modèle du PC814), balayage des valeurs R1/R2 |
| `t5_softrx.py` | Récepteur logiciel appliqué aux signaux simulés |

Principaux résultats : seuils UVLO 3,90–4,09 V / 3,21–3,36 V sur 200 000 cartes simulées ; 22 mA de charge à 4 V dans le pire cas conforme ; période de 20 s tenue dans tous les modes.

Journal complet : [tests de la rév. 2](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/docs/06-tests-rev2.md).

---

## 12. Dépannage

| Symptôme | Causes possibles |
|---|---|
| Rien ne se passe après le branchement | Attendre 4 minutes. Vérifier l'ordre I1 / I2 / A. Mesurer VCAP : doit monter vers 5 V. |
| La C3 Mini démarre puis s'éteint en boucle | Réseau Wi-Fi injoignable (le firmware abandonne sous 3,50 V et réessaie) ; IP fixe conseillée. |
| « Lignes TIC rejetées » élevé en mode standard | Vérifier PC814A / R1 680 Ω / R2 4,7 kΩ ; consulter « Retard du démodulateur » ; essayer un retard imposé dans la configuration. |
| Mode TIC « inconnu » | Signal absent ou inversé (option « signal inversé ») ; bouton « Redétecter le mode TIC ». |
| Page web inaccessible | En mode TIC seule, elle n'est ouverte que 5 minutes (bouton HA ou BOOT) ; elle se ferme sous 3,40 V. |
| Tension mesurée incohérente | Vérifier la broche de mesure (GPIO3 sur la C3 Mini v2.1) et le rapport du pont (3,128). |
| Port USB du PC qui se coupe | Carte rév. 2.0 sans U6 : l'USB recharge le supercondensateur. Passer en rév. 2.1+ ou flasher hors de la carte. |

---

## 13. Évolutions prévues

- **Écran déporté** (ESP32-S3 4" 480×480, type Guition 4848S040) recevant les données toutes les ≈ 5 s :
  - A. **ESP-NOW** avec la carte actuelle (≈ 8–10 mA, aucune modification de l'écran) ;
  - B. **BLE longue portée** avec un nRF52840 (≈ 1 mA) ;
  - C. **868 MHz** si les murs bloquent la 2,4 GHz.
  Détails : [propositions](https://github.com/yessiman81/linky-TIC-ESP32-C3/blob/main/docs/09-propositions-ecran-deporte.md).
- Réveil calé sur les changements de tarif (PJOURF+1) en mode TIC seule.
- Page d'installation du firmware depuis le navigateur (ESP Web Tools).
- Validation sur carte réelle : seuils UVLO, courant de charge, portée Wi-Fi, réception 9600 bauds.

---

## 14. Crédits

- Projet d'origine : [electrocodeur/linky](https://github.com/electrocodeur/linky) (alimentation par la TIC, PC814, supercondensateur).
- Récepteur logiciel autocalibré : idée et algorithme de **Bastien1307**, [TICMeter-by-Bastien1307](https://github.com/Bastien1307/TICMeter-by-Bastien1307) (licence CC BY-NC 4.0), réécrits pour l'ESP32-C3.
- Comparaisons : TICMeter de GammaTroniques, spécifications Enedis-NOI-CPT_02E et Enedis-NOI-CPT_54E.

Notes de conception détaillées : dossier [`docs`](https://github.com/yessiman81/linky-TIC-ESP32-C3/tree/main/docs).
