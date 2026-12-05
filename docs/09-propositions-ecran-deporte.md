# Évolution : écran déporté + envoi radio toutes les ≈ 5 s (propositions)

Écran visé : Guition ESP32-S3-4848S040 (4", 480×480 ST7701 RGB, tactile GT911, N16R8, Wi-Fi + BLE 5). Version 86-box : alimentation secteur et 1 à 3 relais (GPIO40, GPIO2, GPIO1). Pratiquement aucune broche libre. Le boîtier à relais ne rentre pas dans une boîte d'encastrement ronde de 60 mm.

## Budget d'énergie côté TIC (≈ 20 mA garantis)
- Wi-Fi + MQTT toutes les 5 s : impossible (≈ 26–48 mA).
- La lecture d'une trame complète domine : ≈ 20 mA pendant 1–1,5 s (standard), ≈ 2 s (historique mono), ≈ 4 s (historique triphasé).

## A. ESP-NOW, carte rév. 2.2 inchangée (recommandé pour commencer)
- Module TIC : nouveau firmware : deep sleep 5 s → lecture TIC radio coupée → 1 paquet ESP-NOW chiffré → deep sleep.
- **≈ 8 mA (standard), ≈ 10 mA (historique mono)**. Historique triphasé : période 10 s.
- Écran : aucune modification matérielle ; reçoit en ESP-NOW, affiche et sert de passerelle vers Home Assistant. ESPHome a un composant `espnow` et une configuration pour cet écran.
- Risque : portée 2,4 GHz. Mode longue portée Espressif possible des deux côtés.

## B. BLE longue portée (Coded PHY) avec nRF52840
- Module TIC : nouvelle petite carte avec un nRF52840 qui lit l'UART en continu (≈ 1 mA) et diffuse une annonce BLE étendue.
- ≈ 1–1,5 mA en moyenne, tous modes.
- Écran : aucune modification matérielle ; firmware sur mesure (ESPHome ne lit pas le Coded PHY).

## C. Sub-GHz 868 MHz
- Meilleure traversée des murs ; émetteur FSK (type RFM69), quelques ms par 5 s (règle des 1 %).
- Écran : récepteur à brancher sur les broches des relais (GPIO1/GPIO2) → relais inutilisables.

## D. Zigbee (ESP32-C6, comme le TICMeter)
- Seulement si un coordinateur Zigbee existe ; l'écran lirait les valeurs dans Home Assistant.

## Décision proposée
1. A d'abord (rien à fabriquer, firmware des deux côtés, essai de portée).
2. B si la portée est insuffisante ou en historique triphasé.
