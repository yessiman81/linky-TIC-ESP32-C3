# Simulations et contrôles

Scripts Python 3 (numpy, scipy). À lancer depuis ce dossier.

| Script | Contenu |
|---|---|
| `t1_statique.py [fichier.dsn]` | Contrôles du schéma : netlist (schéma, PCB, et DSN KiCad si fourni), ERC, brochages, tenues |
| `t2_alim.py` | Source TIC 50 kHz, charge du supercondensateur, UVLO (Monte Carlo), cycles complets avec la logique du firmware |
| `t3_signal.py` | Réception TIC à travers le modèle du PC814 (1200 et 9600 bauds) |
| `t3b_balayage.py` | Balayage des valeurs R1 / R2 et du rang de CTR |
| `t5_softrx.py` | Récepteur logiciel autocalibré appliqué aux signaux simulés |

Résultats et conclusions : [`RAPPORT_TESTS.md`](RAPPORT_TESTS.md) et [`../docs/06-tests-rev2.md`](../docs/06-tests-rev2.md).

Le modèle du phototransistor est comportemental (retard de descente R2 × K, K = 3 à 12 ns) : les tendances sont fiables, les pourcentages exacts sont à confirmer à l'oscilloscope.
