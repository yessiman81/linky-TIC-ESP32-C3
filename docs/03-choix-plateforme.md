# ESPHome et choix de la carte Wi-Fi (01/12/2026)

## ESPHome
- **Possible** : ESPHome a un composant natif `teleinfo`, en mode historique (1200 bauds) ou standard (9600 bauds), réglé par `historical_mode`.
- **Ce qu'on gagne** : plus de code C++ à maintenir, API native Home Assistant, OTA, capteurs typés.
- **Ce qu'on perd pour un module alimenté par la TIC** :
  1. Le mode TIC est fixé à la compilation : plus de détection automatique ni de choix sur la page web.
  2. Démarrage plus lourd (connexion à l'API), OTA impossible pendant le sommeil.
  3. Pas de récepteur logiciel autocalibré pour le mode standard (voir rév. 2.2).
- **Conclusion** : firmware sur mesure pour le module alimenté par la TIC. ESPHome reste une bonne option pour un écran déporté alimenté sur secteur.

## Carte plus sobre au démarrage : ESP32-C3
- La radio ne démarre que quand le programme lance le Wi-Fi.
- Après un deep sleep, pas de calibration RF complète.
- Radio coupée : environ 13 à 22 mA à 80 MHz. Deep sleep : 5 µA pour la puce seule.
- Pics d'émission comparables à l'ESP8266 (≈ 300 mA) : le supercondensateur reste nécessaire.
- **LOLIN C3 Mini** : même format que le D1 mini → **carte retenue** (v2.1).

## ESP32-C3 SuperMini : possible pour un prototype, avec précautions
1. **Antenne** : premières séries mal conçues → `WiFi.setTxPower(WIFI_POWER_8_5dBm)`. Tester à l'emplacement réel du compteur.
2. **Courant en veille** : de 43 µA à plus de 400 µA selon les séries (LED, régulateur).
3. **Brochage différent du D1 mini** : il faut refaire le PCB. Éviter GPIO2, 8 et 9 (démarrage).
4. **Simplifications** : plus de cavalier D0–RST ni TIC–RX, plus de puce USB-série.

**Pour une version vendue** : module ESP32-C3-MINI-1 soudé directement sur le PCB.

## Plus tard : Zigbee
- ESP32-C6 / H2 : meilleur levier énergétique à terme (c'est le choix du TICMeter et du ZLinky), mais refonte du matériel.
