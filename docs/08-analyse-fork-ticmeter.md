# Fork TICMeter de Bastien1307 : ce qui a été repris

Source : https://github.com/Bastien1307/TICMeter-by-Bastien1307 (ESP32-C6, ESP-IDF, licence **CC BY-NC 4.0** : citer l'auteur, pas d'usage commercial). L'algorithme a été **réécrit** pour l'ESP32-C3 dans [`firmware/linky-c3/softrx.h`](../firmware/linky-c3/softrx.h), avec attribution.

## Ce que fait le fork
- **Récepteur logiciel 9600 bauds** (`soft_rx.c`) : interruption GPIO sur chaque front + horodatage `esp_timer`, reconstruction des octets 7E1.
  - Constat : le démodulateur relâche en retard ; chaque niveau haut est raccourci d'≈ 40 µs et le bas rallongé d'autant ; l'UART échantillonne au milieu du bit (104 µs) et se trompe.
  - Calibration à chaque lecture : 600 paliers, retard testé de 0 à 60 µs, retard = milieu du plateau des meilleurs scores.
  - Filtre : paliers < 12 µs fusionnés ; fin de caractère après 3 ms de repos.
  - Résultats annoncés : erreurs de checksum ≈ 1 300 → 0–3 par lecture, 11 → 41 champs décodés.
- Valeurs corrompues ignorées, valeur précédente conservée.
- Lecture de PJOURF+1 pour signaler les changements HP/HC en quelques secondes.

## Vérification sur notre montage (simulations `t3_signal.py`, `t5_softrx.py`)
- Leur retard mesuré (≈ 40 µs) tombe dans la plage prédite par notre modèle (30–120 µs avec R2 = 10 kΩ).
- Montage d'origine (R1 1,2 k / R2 10 k), 9600 bauds : UART 67 % des cas sans erreur → récepteur logiciel 83 %.
- Avec R1 680 Ω / R2 4,7 kΩ / PC814A : UART 83 % → **récepteur logiciel 100 %**.

## Repris dans linky-c3
1. Récepteur logiciel autocalibré en mode standard (plage 0–80 µs), UART gardé pour l'historique ; correctif matériel R1/R2/PC814A.
2. Diagnostics MQTT : retard calibré, score, erreurs de checksum / parité.
3. Validation numérique et rejet sur parité (déjà en place).
4. À faire : réveil calé sur les changements de tarif en mode cycles ; page d'installation web (ESP Web Tools).
