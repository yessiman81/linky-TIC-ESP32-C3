# Alternatives au supercondensateur 1,5 F (décembre 2026)

Contraintes : rail 5,0 V (HT7550-1, jusqu'à 5,15 V) → tenue ≥ 5,4 V ; pics Wi-Fi ≈ 350 mA → ESR ≲ 0,3 Ω ; logement sous la C3 Mini ≈ 22 × 20 mm, ≤ 10,5 mm d'épaisseur ; empreinte au pas de 12 mm.

| Composant | Tenue | ESR | Taille | Prix unitaire | Verdict |
|---|---|---|---|---|---|
| CAP-XX HY25R58E22V155RN 1,5 F | 5,5 V | 0,18 Ω | 17 × 8,5 × 22 mm, pas 12 | ≈ 2,4 € | Référence actuelle |
| CDE DGH155Q5R5 1,5 F | 5,5 V | 0,16 Ω | idem | ≈ 2,4 € | Même empreinte, délais longs |
| Kyocera AVX SCMR22C155 1,5 F | **5,0 V** | 0,2 Ω | pas 11,5 | ≈ 4 $ | Trop juste pour un rail 5,0 V |
| Kyocera AVX SCMT22F505 5 F | 5,5 V | ≈ 0,1 Ω | 25 × 22 × 12,5, pas 18 | — | Trop gros pour le logement |
| Eaton PHV-5R4V505-R 5 F | 5,4 V | 0,07 Ω | 21,3 × 11 × 32,5, pas 5,3 | ≈ 17,6 € | Possible sur PCB agrandi ; 65 °C max |
| Vishay 196 HVC 5,6 V (15 F / 90 F) | 5,6 V | 10 Ω / 0,18 Ω | 90 F : 35 × 25 × 15 | — | 15 F inutilisable ; 90 F trop gros |
| « Pièces de monnaie » 5,5 V 1,5 F | 5,5 V | ≈ 30 Ω | Ø 21,5 × 8 | — | **Inutilisables** (ESR) |
| LIC 3,8 V (Eaton HSH0820-3R8406 40 F, Vinatech VEL) | 3,8 V | 0,1–0,35 Ω | Ø 8–10 × 20–30 | ≈ 2,5–6 € | Refonte en 3,3 V nécessaire |

## Piles / accus
- Pile non rechargeable : sans intérêt (la TIC alimente en permanence).
- Li-ion / LiPo / LiFePO4 : chargeur nécessaire, pas de charge sous 0 °C, vieillissement à pleine charge en coffret chaud : déconseillé.
- NiMH : durée de vie limitée, fenêtre de tension mal adaptée.
- LTO (titanate) : intéressant (froid, cycles) mais petites cellules rares.

## Conclusion
- La capacité ne limite pas le débit d'envoi : c'est le courant de la TIC (≈ 20 mA). Le 1,5 F reste à 4,9–5,0 V en régime (simulation).
- Garder l'empreinte au pas de 12 mm et commander HY25 **ou** DGH.
- Pour plus de réserve : Eaton PHV 5 F sur un PCB agrandi, ou LIC 3,8 V avec rail 3,3 V.
