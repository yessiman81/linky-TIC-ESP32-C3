# Contrôles et tests de la rév. 2 (journal, décembre 2026)

## Résultats
- Schéma : netlist identique schéma / DSN KiCad 10.0.4 / PCB routé ; ERC sans erreur ; brochages TLV3012, HT7550-1, BAT54C/A, MOSFET, PC814, LM66100 conformes aux fiches.
- Erreur corrigée : J2-7 (mesure) = GPIO3 sur la C3 Mini v2.1 (rangée EN,3,2,1,0,4,5,3V3 / TX,RX,10,8,7,6,GND,VBUS) ; firmware passé de GPIO0 à GPIO3.
- UVLO (Monte Carlo, 200 000 tirages) : marche 3,90–4,09 V, arrêt 3,21–3,36 V.
- Charge au pire cas conforme (13 Vrms / 316 Ω) : 22 mA à 4 V ; 1er envoi ≈ 3 min 45 s ; période de 20 s tenue en standard comme en historique DHCP.
- Réception : R2 = 10 kΩ trop lent pour 9600 bauds dans un tiers des cas (modèle). Confirmé par le fork TICMeter de Bastien1307 (retard mesuré ≈ 40 µs).
- Fuzzing du décodeur : une inversion du bit 6 passe la somme modulo 64 → jusqu'à 16,6 % de valeurs fausses publiées. Corrigé : validation numérique + rejet sur erreur de parité UART → 0 %.

## Firmware
- `PIN_ADC_DEFAUT = 3`, `SEUIL_DEMARRAGE_V = 3,60`, abandon du Wi-Fi sous 3,50 V (évite les coupures UVLO quand la box est coupée).
- `Parser::parityError()` + `TicSerial.onReceiveError()` ; champs numériques : chiffres uniquement.
- Détection de l'alimentation USB (`HWCDC::isPlugged()` ou VCAP < 3,0 V) : pas de mise en veille « tension basse » sur l'USB.

## Rév. 2.1 : anti-retour USB
- Problème : la broche 5V de la C3 Mini est le VBUS de l'USB ; l'USB rechargeait le supercondensateur par la diode interne de Q3, sans limitation.
- Correction : **U6 LM66100DCKR** (TI, SC-70-6, 1,5 A, 79 mΩ, Iq 150 nA) entre le drain de Q3 (réseau VSW) et 5V_C3, en idéal-diode : CE (3) relié à VOUT (6), GND (2), N/C (4) et ST (5) à la masse.
- PCB rerouté : 514 segments, 33 vias, 0 violation, tous réseaux connectés.

## Mode « alimentation USB permanente »
- Matériel : aucune modification avec la rév. 2.1. L'USB alimente la C3 Mini, U6 bloque le retour vers le supercondensateur, la TIC le garde plein (≈ 5,0 V) → secours sans coupure si l'USB disparaît.
- Firmware : envoi **à chaque changement** des données du compteur, au plus toutes les **5 s** (réglable 3–120 s), envoi forcé au moins toutes les **120 s** (réglable 5–120 s).
- Repli : VCAP < 4,3 V (et > 3,0 V) = l'USB ne fournit pas → cycles deep sleep ; nouvel essai toutes les 10 min.
- Montage : la fiche USB-C sort côté bornier, à ≈ 10 mm au-dessus du PCB ; prévoir un câble coudé et une découpe du boîtier.

## Rév. 2.2 : réception 9600 bauds
- Matériel : **U3 PC814A** (CTR 50–150 %, équivalent LTV-814A), **R1 680 Ω**, **R2 4,7 kΩ**. Valeurs seulement, routage inchangé.
- Firmware : `softrx.h`, récepteur logiciel autocalibré en mode standard (idée et algorithme de Bastien1307, CC BY-NC 4.0, réécrits). Interruption GPIO en IRAM + `esp_timer`, anneau de 2048 fronts, calibration sur 600 paliers / 0–80 µs, filtre 12 µs, fin de caractère après 3 ms.
- Diagnostics Home Assistant : `tic_err`, `tic_ok`, `rx_retard`, `rx_score`, `rx_parite`.
- Tests : `test_softrx.cpp` sur fronts simulés de trames réelles (6 cas) → 3/3 trames dans tous les cas, y compris ceux où l'UART idéal donne 0/3.
- Simulation globale : montage d'origine + UART 67 % des cas sans erreur ; rév. 2.2 + récepteur logiciel 100 %.

## Pages web et étiquettes TIC (firmware 2.2.0-c3)
- `/` = Lecture, `/config` = configuration, `/update` = mise à jour, `/donnees.json` = données.
- **Toutes les étiquettes TIC** des spécifications Enedis 02E (historique) et 54E (standard) sont décodées ; toute autre étiquette est conservée et affichée.
- Tests : `test_couverture.cpp` + `frames_exemples.h` (6 configurations) → aucune étiquette perdue.

## Points ouverts
- Mode USB, récepteur logiciel et pages web compilés mais **pas encore testés sur carte**.
- En mode USB, le Wi-Fi actif peut retarder les interruptions : surveiller `rx_parite` et `tic_err`.
- Interprétation de PPOT (bits 1-3 = phase absente) et des codes d'action de PJOURF+1 à confirmer sur un vrai compteur.
