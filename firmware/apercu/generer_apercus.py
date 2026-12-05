#!/usr/bin/env python3
"""Régénère les aperçus hors module des pages web à partir du code du firmware.

  cd firmware/apercu && python3 generer_apercus.py

1. extrait du .ino le code de la page de configuration et de la page de lecture ;
2. le compile sur PC avec g++ (shim.cpp, shim_lecture.cpp : String / WebServer simulés) ;
3. l'exécute avec une configuration d'exemple et les trames de ../test/frames_exemples.h ;
4. écrit apercu-page-web-linky.html et apercu-page-lecture-linky.html.
"""
import json, os, re, subprocess

ICI = os.path.dirname(os.path.abspath(__file__))
INO = os.path.join(ICI, '..', 'linky-c3', 'linky-c3.ino')
INC = ['-I' + os.path.join(ICI, '..', 'linky-c3'), '-I' + os.path.join(ICI, '..', 'test')]
EXEMPLES = [('hist_base', 'Historique mono Base'), ('hist_hc', 'Historique mono HC/HP'), ('hist_ejp', 'Historique mono EJP'),
            ('hist_tri_tempo', 'Historique triphasé Tempo (+ dépassement)'), ('std_hc', 'Standard mono HC/HP'),
            ('std_tri_prod', 'Standard triphasé producteur')]
BANDEAU_CONFIG = '<div style="background:#fff4d6;border:1px solid #e0b84c;border-radius:6px;padding:8px;font-size:.85em;margin-bottom:8px"><b>Aperçu hors module.</b> Page générée sur PC par le code <code>pageRacine()</code> du firmware, avec une configuration et une trame standard d\'exemple. Sur le module, elle est servie par l\'ESP32-C3 (point d\'accès « Linky-xxxxxx » ou adresse IP). Ici, « Enregistrer » affiche ce que le module recevrait.</div>'
SCRIPT_CONFIG = '<div id=envoi style="display:none;margin-top:12px;background:#eef6ee;border:1px solid #9c9;border-radius:6px;padding:8px;font-size:.85em"></div>\n<script>\n// Aperçu seulement : on intercepte l\'envoi pour montrer les champs que pageSave() lirait.\ndocument.querySelector(\'form\').addEventListener(\'submit\', function (e) {\n  e.preventDefault();\n  var d = new FormData(this), t = \'<b>POST /save</b> (le module enregistre puis redémarre)<br><table style="width:100%">\';\n  d.forEach(function (v, k) {\n    if ((k === \'pass\' || k === \'mw\') && v === \'\') v = \'(vide : inchangé)\';\n    else if (k === \'pass\' || k === \'mw\') v = \'•\'.repeat(v.length);\n    t += \'<tr><td><code>\' + k + \'</code></td><td>\' + String(v).replace(/</g, \'&lt;\') + \'</td></tr>\';\n  });\n  [\'sip\', \'lg\', \'us\', \'sr\', \'ti\'].forEach(function (k) { if (!d.has(k)) t += \'<tr><td><code>\' + k + \'</code></td><td>(non coché)</td></tr>\'; });\n  var b = document.getElementById(\'envoi\'); b.innerHTML = t + \'</table>\'; b.style.display = \'block\'; b.scrollIntoView();\n});\ndocument.querySelectorAll(\'a\').forEach(function(a){a.addEventListener(\'click\',function(e){e.preventDefault();alert(\'Sur le module, ce lien ouvre \'+a.getAttribute(\'href\'))})});void(0)&&document.querySelector(\'a[href="/update"]\').addEventListener(\'click\', function (e) {\n  e.preventDefault(); alert(\'Sur le module, ce lien ouvre la mise à jour du firmware (fichier .bin).\');\n});\n</script></html>'
BANDEAU_LECTURE = '<div style="max-width:860px;margin:12px auto 0;background:#fff4d6;border:1px solid #e0b84c;border-radius:6px;padding:8px 12px;font-size:.85em;line-height:1.9"><b>Aperçu hors module.</b> Données produites sur PC par le code du firmware (<code>donneesJson()</code>) à partir de trames contenant toutes les étiquettes Enedis de chaque configuration. Exemple : <button onclick="ex=\'hist_base\';maj()">Historique mono Base</button> <button onclick="ex=\'hist_hc\';maj()">Historique mono HC/HP</button> <button onclick="ex=\'hist_ejp\';maj()">Historique mono EJP</button> <button onclick="ex=\'hist_tri_tempo\';maj()">Historique triphasé Tempo (+ dépassement)</button> <button onclick="ex=\'std_hc\';maj()">Standard mono HC/HP</button> <button onclick="ex=\'std_tri_prod\';maj()">Standard triphasé producteur</button></div>'
MOCK_LECTURE = '<script>var EX=__EX__,ex="std_hc",t0=Date.now();window.fetch=function(u){var d=JSON.parse(JSON.stringify(EX[ex]));var dt=Math.floor((Date.now()-t0)/1000);d.uptime+=dt;d.age=dt%3;d.lignes.forEach(function(l){if(l[0]=="Puissance apparente soutirée")l[1]=String(Math.max(0,Number(l[1])+Math.round(Math.random()*60-30)));});return Promise.resolve({json:function(){return d}})};document.addEventListener("click",function(e){var a=e.target.closest("nav a");if(a){e.preventDefault();alert("Sur le module, ce lien ouvre "+a.getAttribute("href"))}});</script>'

def bloc(s, debut, fin):
    i = s.index(debut)
    return s[i:s.index(fin, i)]

def main():
    os.chdir(ICI)
    s = open(INO, encoding='utf-8').read()
    # --- page de configuration
    consts = ''.join(l + '\n' for l in s.splitlines() if l.startswith('static const') and ('PERIODE_USB' in l or 'CFG_MAGIC' in l))
    fw = re.search(r'#define FW_VERSION .*', s).group(0)
    open('page_extraite.inc', 'w', encoding='utf-8').write(
        fw + '\n' + consts + bloc(s, 'struct Config {', 'uint16_t periodeEff') + '\n' + bloc(s, 'String esc(const char *s) {', 'void copierArg('))
    subprocess.check_call(['g++', '-std=c++11', '-Wno-unused', *INC, 'shim.cpp', '-o', 'shim_config'])
    page = subprocess.check_output(['./shim_config']).decode('utf-8')
    page = page.replace('<p><a href=/>', BANDEAU_CONFIG + '<p><a href=/>', 1).replace('</html>', SCRIPT_CONFIG, 1)
    open('apercu-page-web-linky.html', 'w', encoding='utf-8').write(page)
    # --- page de lecture
    a = s.index('String lower(const char *s)')
    k = s.index('String jsonDonnees()', a)
    open('lecture_extraite.inc', 'w', encoding='utf-8').write(
        bloc(s, 'String jsonTxt(', 'void pageDonnees()').replace('PROGMEM', '').replace('RTC_DATA_ATTR ', '')
        + s[a:k] + bloc(s, 'String jsonDonnees()', '// Diagnostics de réception'))
    subprocess.check_call(['g++', '-std=c++11', '-Wno-unused', *INC, 'shim_lecture.cpp', '-o', 'shim_lecture'])
    ex = {i: json.loads(subprocess.check_output(['./shim_lecture', i]).decode('utf-8')) for i, _ in EXEMPLES}
    html = re.search(r'PAGE_LECTURE\[\] PROGMEM = R"HTML\((.*?)\)HTML"', s, re.S).group(1)
    boutons = ' '.join('<button onclick="ex=\'%s\';maj()">%s</button>' % (i, t) for i, t in EXEMPLES)
    bandeau = re.sub(r'Exemple : .*</div>$', 'Exemple : ' + boutons + '</div>', BANDEAU_LECTURE, flags=re.S)
    html = html.replace('<main>', bandeau + '<main>', 1).replace('<script>', MOCK_LECTURE.replace('__EX__', json.dumps(ex, ensure_ascii=False)) + '<script>', 1)
    open('apercu-page-lecture-linky.html', 'w', encoding='utf-8').write(html)
    for f in ('shim_config', 'shim_lecture'):
        os.remove(f)
    print('Aperçus régénérés : apercu-page-web-linky.html, apercu-page-lecture-linky.html')

if __name__ == '__main__':
    main()
