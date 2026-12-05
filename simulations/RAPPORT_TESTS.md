# Rapport de contrôle : linky-rev2 (LOLIN C3 Mini) — 01/12/2026

Tout est rejouable : `python3 t1_statique.py`, `python3 t2_alim.py`, `python3 t3_signal.py`, `python3 t3b_balayage.py`,
et dans `linky-c3/test/` : `g++ -std=c++11 -I../linky-c3 test_parser.cpp && ./a.out` puis `test_fuzz.cpp`.

## 1. Schéma (contrôles statiques) : 27 OK, 4 avertissements, 0 erreur après correction
- Netlist identique entre le schéma, ton export DSN KiCad 10.0.4 et le PCB routé (16 réseaux). `U2-2@1` dans le DSN = languette du SOT-89, reliée à VIN : normal.
- ERC : aucun réseau à une seule broche, aucune sortie en conflit, aucune broche flottante (11 broches marquées NC).
- Brochages vérifiés sur les fiches : TLV3012 (1 OUT, 2 V−, 3 IN+, 4 IN−, 5 REF, 6 V+), HT7550-1 SOT-89 (1 GND, 2 VIN, 3 VOUT), BAT54C/A, SOT-23 des MOSFET, PC814.
- **Erreur trouvée (corrigée dans le firmware)** : J2-7 tombe sur la broche « 3 » de la C3 Mini v2.1 (GPIO3), le firmware lisait GPIO0 par défaut. La mesure de tension aurait été fausse et la gestion « tension basse » inopérante.
- Avertissements (acceptables) : SMAJ20CA à 8 % de marge (18,4 V crête pour 20 V de veille, claquage ≥ 22,2 V) ; supercap et TLV3012B à 6 % (5,15 V max pour 5,5 V).

## 2. Alimentation (simulation 50 kHz + cycles)
- UVLO, 200 000 tirages (résistances 1 %, référence 1 % + dérive, décalage ±6 mV) : marche 3,90–4,09 V, arrêt 3,21–3,36 V, hystérésis ≥ 0,67 V.
- Courant de charge, source TIC la plus faible conforme à la spéc. (13 Vrms / 316 Ω) : 31 mA à 0,5 V, 22 mA à 4 V, 20 mA à 4,9 V.
- Premier envoi : ≈ 3 min 45 s après branchement.
- Spéc. minimale, période 20 s ou 60 s, standard ou historique avec DHCP : le supercap reste entre 4,9 et 5,0 V, aucune coupure.
- Box coupée : firmware d'origine = 12 coupures UVLO en 30 min (redémarrages à froid) ; firmware corrigé = 0 coupure, VCAP ≥ 3,50 V.
- TIC à 30–50 % de la spéc. : fonctionne en espaçant les envois (réveils « tension basse »).
- Portail web sur TIC seule : ≈ 30 s puis arrêt automatique → configurer avec l'USB.

## 3. Réception TIC (modèle comportemental du PC814, à confirmer à l'oscilloscope)
- 1200 bauds (historique) : le montage actuel (R1 1,2 k, R2 10 k) passe dans 90–100 % des cas.
- 9600 bauds (standard) : R2 = 10 k est trop lent dans un tiers des cas (descente ≈ 30–120 µs pour un bit de 104 µs).
- Compromis conseillé : **PC814A, R1 = 680 Ω, R2 = 4,7 kΩ** → 9600 bd : 83 %, 1200 bd : 100 % dès 3 V crête. Impédance vue par la TIC ≈ 850 Ω (spéc. 500–2000 Ω).
- Limite connue : sous 1,2 V crête (minimum de la spéc.), aucun montage à LED ne détecte.

## 4. Firmware
- Tests unitaires : OK (avec AddressSanitizer/UBSan). Flux aléatoire 20 Mo : 0 trame acceptée, aucun débordement.
- Fuzzing (200 000 trames corrompues par cas) : une inversion du bit 6 n'est pas vue par la somme modulo 64.

| Erreur injectée | Valeur fausse publiée, avant | après |
|---|---|---|
| 1 bit inversé | 2,4 % (hist.) / 1,1 % (std) | 0 % |
| bit 6 inversé | 16,6 % / 7,7 % | 0 % |
| octet aléatoire | 0,13 % / 0,06 % | 0 % |
| rafale 2–6 octets | 0,22 % / 0,10 % | 0,03 % / 0,02 % |

- Corrections : champs numériques validés (chiffres seulement), erreurs de parité de l'UART → trame rejetée, `PIN_ADC_DEFAUT = 3`, démarrage du cycle à 3,60 V, abandon du Wi-Fi sous 3,50 V. Compilation et édition de liens ESP32-C3 OK.

## 5. Points matériels à retenir
- **USB branché sur la carte** : le 5V de la C3 Mini est le VBUS de l'USB ; il recharge le supercap à travers la diode interne de Q3, sans limitation. Brancher l'USB quand le supercap est déjà chargé, ou flasher la C3 Mini hors du support.
- Hypothèses des simulations : régulateur 3,3 V de la C3 Mini ≈ 0,1 V de chute à 100 mA, ESR supercap 0,2 Ω, profil de consommation du bilan du 01/12.
