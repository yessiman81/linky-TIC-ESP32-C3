# Bilan de consommation : rail 5 V (rév. 2) ou rail 3,3 V

Toutes les valeurs ci-dessous sont des **estimations**, issues des fiches techniques et de la spécification Enedis. Elles sont à confirmer par une mesure sur le prototype.

## Principe : tout est linéaire, donc on compte des milliampères
La chaîne d'alimentation est TIC → pont → LDO d'entrée → stockage → (LDO de la C3 Mini) → ESP32-C3. Les deux régulateurs sont **linéaires** : le courant tiré à la TIC est égal au courant consommé par l'ESP. La tension du rail ne joue que sur le courant que la TIC peut fournir et sur la taille de la réserve.

## Ce que la TIC peut fournir (spécification Enedis-NOI-CPT_54E)
- **À vide : 13 Vrms maximum**, soit 18,4 V crête et environ 17,8 V après le pont.
- **En charge : 6 Vrms ±10 % à 50 kHz**, **130 mW minimum** sur des charges de 225 à 335 Ω.
- Courant garanti : **≈ 20 à 24 mA eff.**
- Résistance interne estimée ≈ 330 Ω ; courant de court-circuit ≈ 40 mA eff.
- Avec un régulateur linéaire, le courant disponible est d'environ 25 à 35 mA entre 3,5 et 5 V, et d'environ 20 mA dans le pire cas conforme.

## Conséquences de sécurité (corrigées dans la rév. 2)
- **Le MCP1702 ne tient pas** (13,2 V max en fonctionnement) → **HT7550-1** (entrée 24 V).
- **TVS de 20 V** (SMAJ20CA) et non de 12 V ; condensateurs d'entrée **25 V**.

## Consommation de l'ESP32-C3 par réveil (mode cycles)

| Phase | Courant | Durée | Charge |
|---|---|---|---|
| Démarrage après deep sleep | ≈ 25 mA | ≈ 0,25 s | 6 mC |
| Mesure + lecture TIC (radio coupée, 80 MHz) | ≈ 20 mA | 1,5 s (standard) / 3 s (historique) | 30 / 60 mC |
| Connexion Wi-Fi rapide (canal + BSSID + IP fixe) | ≈ 90 mA | ≈ 0,6 s (1,5 s avec DHCP) | 54 mC (135 avec DHCP) |
| MQTT + publication | ≈ 90 mA | ≈ 0,4 s | 36 mC |
| **Total par cycle** | | **2,8 à 5,2 s** | **126 à 237 mC** |

Courant moyen (veille de la carte ≈ 0,6 mA avec la LED RGB, ≈ 15 µA sans elle) :

| Cas | Période 20 s | Période 60 s |
|---|---|---|
| Standard, IP fixe, LED retirée | 6,3 mA | 2,1 mA |
| Standard, IP fixe, avec LED | 6,8 mA | 2,7 mA |
| Historique, DHCP, avec LED | 12,3 mA | 4,5 mA |

→ Tout reste sous les ≈ 20 mA garantis. Une période de 20 s est tenable ; préférer l'IP fixe.

## Comparaison avec le TICMeter (GammaTroniques)
- ESP32-C6 + supercondensateur, rail de l'ordre de 5 V.
- Attend 4,0 V avant de démarrer (seuil logiciel), même principe que notre UVLO matériel.
- Light sleep automatique ; période d'envoi 30 s minimum.

## Ce que changerait le passage au 3,3 V

| | Rail 5 V (rév. 2) | Rail 3,3 V |
|---|---|---|
| Régulateur d'entrée | HT7550-1 | HT7533-1 |
| Alimentation de la C3 Mini | broche 5V | broche 3V3 directe |
| Stockage | EDLC 1,5 F / 5,5 V | LIC 3,8 V de 25 à 40 F |
| Fenêtre utile | 4,0 → 3,3 V : ≈ 1 C | 3,2 → 3,0 V : 5 à 8 C |
| Courant TIC disponible | référence | ≈ +15 % |
| Première charge | ≈ 3 à 4 min | ≈ 10 à 15 min |
| Contraintes | aucune tension minimale | LIC jamais sous 2,2 V |

## Conclusion
- **On garde le rail 5 V**. Le 3,3 V n'apporte qu'environ +15 % de courant.
- Les vrais gains : IP fixe (≈ −40 % par cycle), retirer la LED RGB (≈ −0,5 mA), mode standard, période ≥ 30 s si la TIC est faible.
