# Module Linky TIC → Home Assistant : version LOLIN C3 Mini

## Contenu
- `linky-c3/linky-c3.ino` + `tic_parser.h` : le firmware.
- `test/test_parser.cpp` : tests du décodeur TIC sur PC (`g++ -I../linky-c3 test_parser.cpp && ./a.out`).
- `PCB_REV2_C3.md` : cahier des charges du PCB rév. 2 (schéma, composants, routage).

## Compilation (Arduino IDE)
1. Gestionnaire de cartes : **esp32 by Espressif** (testé avec la version 4.0.0 ; la 3.x convient aussi).
2. Carte : **LOLIN C3 Mini** ; « USB CDC On Boot » : **Enabled**.
3. Bibliothèque : **PubSubClient** (Nick O'Leary).
4. Téléverser par l'USB. Aucun cavalier à retirer.

## Premier démarrage
1. Brancher l'USB (le point d'accès consomme plus que ce que fournit la TIC).
2. Se connecter au réseau Wi-Fi `Linky-xxxxxx` (mot de passe `linkyconfig`), puis ouvrir 192.168.4.1.
3. Renseigner :
   - le Wi-Fi et le serveur MQTT ;
   - le mode TIC (Automatique par défaut) ;
   - **le GPIO de mesure de tension** (numéro sérigraphié sur la C3 Mini) ;
   - éventuellement une IP fixe.
4. Ensuite, pour rouvrir la page :
   - appuyer sur **BOOT dans les 3 s qui suivent un RESET** (la LED s'allume en bleu pendant cette fenêtre) ;
   - ou utiliser le bouton « Interface web » dans Home Assistant.

## Ce que fait le firmware à chaque cycle (60 s par défaut)
1. CPU à 80 MHz, radio éteinte : mesure de la tension du supercondensateur, lecture d'une trame TIC complète et valide (détection automatique historique / standard).
2. Wi-Fi (reconnexion rapide sur le canal et le point d'accès mémorisés, puissance réduite) → MQTT :
   - découverte automatique dans Home Assistant (au premier envoi ou si les données changent) ;
   - JSON `<préfixe>/state` ;
   - anciens topics (option).
3. Deep sleep jusqu'au cycle suivant.

## État
- Le décodeur TIC est testé sur PC.
- Le firmware se compile et s'assemble sans erreur avec le core arduino-esp32 4.0.0 pour la LOLIN C3 Mini.
- Il **n'a pas encore été testé sur une carte réelle**.

## Mode « alimentation USB permanente » (02/12/2026, PCB rév. 2.1)
- Page web : cocher « Alimentation USB 5 V permanente », puis régler l'intervalle minimum (5 s par défaut, 3 à 120 s)
  et l'envoi forcé (120 s par défaut, 120 s au plus).
- L'ESP reste éveillé (Wi-Fi en modem-sleep, 160 MHz) et lit la TIC en continu. Il publie à chaque changement des
  données du compteur (au plus une fois par intervalle minimum), et au moins toutes les 120 s même si rien ne change.
- Topic `<préfixe>/alim` : `usb` ou `tic` (retenu).
- Repli automatique : si VCAP passe sous 4,3 V (la carte vide le supercondensateur, donc l'USB ne fournit rien), retour aux cycles avec deep sleep ; nouvel essai du mode USB toutes les 10 min.
- Nécessite le PCB rév. 2.1 (U6 LM66100) pour que l'USB ne recharge pas le supercondensateur.

## Récepteur logiciel autocalibré (mode standard 9600 bauds, 02/12/2026)
- `softrx.h` : fronts horodatés sous interruption GPIO → paliers → retard mesuré à chaque lecture
  (600 paliers, 0 à 80 µs, milieu du plateau, score ≥ 90 %) → octets 7E1 → décodeur habituel.
  Idée et algorithme de Bastien1307 (fork TICMeter, CC BY-NC 4.0), réécrits pour l'ESP32-C3.
- Page web : « récepteur logiciel » (coché par défaut) et « retard imposé » (0 = automatique).
- Le mode historique (1200 bauds) reste sur l'UART.
- Diagnostics publiés : `tic_err`, `tic_ok`, `rx_retard` (µs), `rx_score` (%), `rx_parite`.
- Test sur PC : `cd test && python3 gen_edges.py && g++ -std=c++11 -I../linky-c3 test_softrx.cpp && ./a.out`.

## Page « Lecture » (02/12/2026)
- `/` : tableau des données du compteur (comme la page TICMeter de Domoticz), rafraîchi toutes les 3 s via `/donnees.json`.
  `/config` : configuration. `/update` : mise à jour. Au premier démarrage (point d'accès sans configuration), `/` = configuration.
- Disponible en permanence en mode USB ; en mode TIC seule, pendant la fenêtre web de 5 min (bouton BOOT ou commande MQTT `web`),
  avec lecture du compteur en continu pendant cette fenêtre.
- Codes historiques traduits (Tempo, Heures pleines jour bleu…), index nommés (Heures creuses, Tempo bleu HC, fournisseur 01…).
- Aperçus hors module : `apercu/` (pages générées sur PC à partir du code du firmware).

## Toutes les étiquettes TIC (02/12/2026)
- Décodées : historique (Base, HC, EJP + PEJP, Tempo, IMAX1-3, PMAX, PPOT, HHPHC, ADPS, trames courtes ADIR1-3 du triphasé)
  et standard (DATE, VTIC, PRM, EASF01-10, EASD01-04, EAIT, ERQ1-4, SINSTS1-3, SMAXSN1-3 et -1, SMAXIN et -1,
  CCASN-1, CCAIN et -1, UMOY1-3, STGE décodé, RELAIS, NJOURF, NJOURF+1, PJOURF+1, PPOINTE, MSG1, MSG2).
- Toute autre étiquette (MOTDETAT, DPM1-3, FPM1-3, étiquettes futures) est conservée et affichée telle quelle.
- Noms des index fournisseur appris (NTARF + LTARF) : « Index fournisseur 01 (HEURES CREUSES) ».
- `test/test_couverture.cpp` + `test/frames_exemples.h` : 6 configurations (historique Base, HC, EJP, triphasé Tempo ;
  standard mono HC, triphasé producteur), aucune étiquette perdue.
