# Générateur du projet KiCad et routeur

Outils Python qui ont servi à produire le projet KiCad de la rév. 2 (schéma, PCB, nomenclature), à le router et à exporter les fichiers de fabrication. Ils sont fournis pour la traçabilité.

| Script | Rôle |
|---|---|
| `build.py` + `gen_base.py` | Génère le schéma (`.kicad_sch`), le PCB placé (`.kicad_pcb`) et la BOM à partir de la liste des composants |
| `check.py` | Vérifie que la netlist du schéma est identique à celle du PCB |
| `router.py` | Routeur A* 2 couches (isolement 0,2 mm, pistes 0,3 à 0,5 mm, zone antenne interdite) |
| `silk.py` | Place les repères de sérigraphie sans chevauchement (pastilles, contours, autres textes) → `silk.json`, lu par `gen_base.py` et `export.py` |
| `verify.py` | Contrôle d'isolement et de connectivité du routage |
| `export.py` | PCB routé, session Specctra (`.ses`), Gerber, perçages, CPL et BOM JLCPCB |
| `rsch.py`, `apercu_pcb.py` | Aperçus en image |
| `comps.json`, `geom.json` | Composants, réseaux et géométrie des pastilles (utilisés par les simulations) |

> Ces scripts contiennent encore les chemins absolus de l'environnement où ils ont été écrits (`/home/claude/...`) : à adapter avant de les relancer. Pour modifier la carte, le plus simple est de travailler directement dans KiCad sur `hardware/kicad/linky-rev2.kicad_pro`.

> Le routeur parcourt des ensembles Python : lancer `PYTHONHASHSEED=0 python3 router.py` pour retrouver exactement le routage de la rév. 2.3 (avec une autre graine, le réseau 5V_C3 peut ne pas aboutir).
