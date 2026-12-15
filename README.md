# linky-TIC-ESP32-C3
📡 Connexion au compteur Linky via la Télé-information Client (TIC).
🏠 Envoi des données vers Home Assistant grâce au protocole MQTT.
⚡ Suivi de la consommation électrique en temps réel.
🔧 Code AUTO pour s'adapter à votre installation.

Module qui se branche sur le bornier TIC du Linky (**I1, I2, A**), **s'alimente sur le compteur lui-même** (aucun fil d'alimentation), lit les trames et les publie en Wi-Fi vers MQTT avec la découverte automatique Home Assistant.

![PCB rév. 2.3 avec ses composants (aperçu 3D JLCPCB)](docs/images/pcb-rev2.3-jlcpcb.jpg)

> **État (décembre 2026)** : PCB rév. 2.3 routé et vérifié, firmware 2.2.0-c3 compilé et testé sur PC. **Pas encore validé sur une carte réelle.**

📖 **Documentation complète : [wiki](wiki/Home.md)** (principe, électronique, alimentation, réception, firmware, installation, Home Assistant, fabrication, tests, dépannage).

---

## Points clés

- **Alimentation par la TIC** : pont BAT54 → régulateur HT7550-1 (5,0 V, entrée 24 V) → supercondensateur 1,5 F / 5,5 V → coupure basse tension (TLV3012B, marche 3,97 V / arrêt 3,31 V) → idéal-diode LM66100 → LOLIN C3 Mini. Démarrage automatique environ 4 minutes après le branchement.
- **Mode AUTO** : détection automatique historique (1200 bauds) / standard (9600 bauds), ou mode imposé.
- **Toutes les étiquettes TIC** : Base, HC/HP, EJP, Tempo, triphasé, production, registre de statuts décodé, calendrier tarifaire… Une trame n'est acceptée que si toutes ses lignes sont valides (somme de contrôle, parité, chiffres).
- **Mode standard fiabilisé** : récepteur logiciel autocalibré qui compense le retard de l'optocoupleur (d'après Bastien1307), + PC814A / R1 680 Ω / R2 4,7 kΩ.
- **Deux modes de fonctionnement** :
  - **TIC seule** : envoi toutes les 20 à 3600 s (60 s par défaut), deep sleep entre deux envois ;
  - **USB permanent** : envoi à chaque changement (au plus toutes les 5 s, au moins toutes les 120 s), repli automatique sur la TIC si l'USB disparaît.
- **Pages web** sur le module : **Lecture** (toutes les données, rafraîchies toutes les 3 s) et **Configuration** (Wi-Fi, MQTT, mode TIC, périodes, IP fixe…), mise à jour du firmware par `/update`.
- **Home Assistant** : MQTT Discovery (capteurs créés automatiquement, index utilisables dans le tableau Énergie), boutons « Interface web » et « Redétecter le mode TIC », capteurs de diagnostic.

| Page de lecture | Page de configuration |
|---|---|
| ![Lecture](docs/images/page-lecture-standard.png) | ![Configuration](docs/images/page-configuration.png) |

Aperçus interactifs à ouvrir dans un navigateur : [`firmware/apercu`](firmware/apercu).

---

## Contenu du dépôt

```
firmware/
  linky-c3/            linky-c3.ino, tic_parser.h, softrx.h (Arduino, arduino-esp32 3.x/4.x)
  test/                tests sur PC : décodeur, couverture des étiquettes, fuzzing, récepteur logiciel
  apercu/              aperçus HTML des pages web + script de régénération
  README.md            détails du firmware
hardware/
  kicad/               projet KiCad : schéma, PCB routé, session .ses, empreinte du supercondensateur, BOM
  fabrication/         Gerber (+ zip), CPL et BOM au format JLCPCB
  generateur/          scripts de génération, routage et export (traçabilité)
simulations/           contrôles du schéma, alimentation, réception TIC, récepteur logiciel
docs/                  notes de conception et journal des tests
wiki/                  page wiki complète (à copier dans le wiki GitHub)
```

---

## Démarrage rapide

1. **Firmware** : Arduino IDE, carte « LOLIN C3 Mini », « USB CDC On Boot : Enabled », bibliothèque PubSubClient ≥ 2.8. Ouvrir `firmware/linky-c3/linky-c3.ino` et téléverser par l'USB-C.
2. **Configuration** : au premier démarrage, se connecter au point d'accès `Linky-xxxxxx` (mot de passe `linkyconfig`) et renseigner Wi-Fi et MQTT. Garder l'USB branché pendant la configuration.
3. **Câblage** : bornes **I1, I2, A** du Linky vers le bornier de la carte, dans l'ordre sérigraphié.
4. **Home Assistant** : l'appareil « Linky » apparaît dans l'intégration MQTT après le premier envoi.

## Tests

```bash
cd firmware/test
g++ -std=c++11 -I../linky-c3 test_parser.cpp -o t && ./t
g++ -std=c++11 -I../linky-c3 test_couverture.cpp -o t && ./t
g++ -std=c++11 -I../linky-c3 test_fuzz.cpp -o t && ./t
python3 gen_edges.py && g++ -std=c++11 -I../linky-c3 test_softrx.cpp -o t && ./t
cd ../../simulations && python3 t1_statique.py && python3 t2_alim.py
```

## Fabrication

Les Gerber, le CPL et la BOM sont dans [`hardware/fabrication`](hardware/fabrication). Avant une commande : ouvrir le projet dans KiCad, mettre à jour les empreintes, couler le plan de masse, lancer le DRC et **regénérer les Gerber depuis KiCad** (voir le [wiki](wiki/Home.md#10-fabrication-du-pcb)).

## Évolutions prévues

Écran déporté ESP32-S3 4" recevant les données toutes les ≈ 5 s (ESP-NOW, BLE longue portée ou 868 MHz) : voir [`docs/09-propositions-ecran-deporte.md`](docs/09-propositions-ecran-deporte.md).

## Crédits

- Projet d'origine : [electrocodeur/linky](https://github.com/electrocodeur/linky).
- Récepteur logiciel autocalibré : idée et algorithme de [Bastien1307](https://github.com/Bastien1307/TICMeter-by-Bastien1307) (CC BY-NC 4.0), réécrits pour l'ESP32-C3.
