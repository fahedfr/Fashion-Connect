# -*- coding: utf-8 -*-
"""
Fabrique les projets autonomes comme « commande nv module sans sms » (dossier code_modules/) :
  Module-Commande/ : commande.cpp, commande.h, commandechart.cpp, commandechart.h, mainwindow.h,
                     commande.ui, resources_commande.qrc, Module-Commande.pro, LISEZMOI.txt
  Module-Produit/  : produit.cpp, produit.h, mainwindow.h, produit.ui, ...
  Module-Accueil-Produit-Commande/ : accueil.*, produit.*, commande.*, commandechart.*, darsan3a.* (commun)
Le code commun du style liquide (fenêtres, langue, Mon compte, mode sombre...) est rangé DANS ces fichiers.
Pas de page de connexion : le module s'ouvre directement (compte administrateur).
Usage : python outils_projets_modules.py
"""
import pathlib, shutil, re

RACINE = pathlib.Path(__file__).resolve().parent
SORTIE = RACINE / "code_modules"

COMMUN = ["design", "langue", "parametres"]
RACINE_CPP = ["connection.cpp", "mainwindow.cpp", "main.cpp"]
RACINE_H = ["connection.h", "modules.h"]
ARDUINO = ["entreestock.cpp", "entreestockinterface.cpp", "entreestock.h", "fenetrearduino.h"]

# nom : fichiers produits -> liste de (fichier de sortie, dossiers/fichiers sources)
PROJETS = {
    "Commande": dict(
        titre="MODULE COMMANDE", barre="commande", modules=["PRODUIT", "COMMANDE"],
        cpp={"commande.cpp": ["*commun", "produit", "commande/commande.cpp"],
             "commandechart.cpp": ["commande/commandechart.cpp"]},
        h={"commande.h": ["*commun", "produit", "commande/commande.h"],
           "commandechart.h": ["commande/commandechart.h"]},
        ui="commande"),
    "Produit": dict(
        titre="MODULE PRODUIT", barre="produit", modules=["PRODUIT"],
        cpp={"produit.cpp": ["*commun", "produit"]},
        h={"produit.h": ["*commun", "produit"]},
        ui="produit"),
    "Accueil-Produit-Commande": dict(
        titre="MODULES ACCUEIL + PRODUIT + COMMANDE (version intégrée)", barre="accueil produit commande",
        modules=["ACCUEIL", "PRODUIT", "COMMANDE"],
        cpp={"darsan3a.cpp": ["*commun"], "accueil.cpp": ["accueil"], "produit.cpp": ["produit"],
             "commande.cpp": ["commande/commande.cpp"], "commandechart.cpp": ["commande/commandechart.cpp"]},
        h={"darsan3a.h": ["*commun"], "produit.h": ["produit"], "commande.h": ["commande/commande.h"],
           "commandechart.h": ["commande/commandechart.h"], "accueil.h": ["accueil"]},
        ui="darsan3a"),
    "Accueil-Commande": dict(
        titre="MODULES ACCUEIL + COMMANDE", barre="accueil commande",
        modules=["ACCUEIL", "PRODUIT", "COMMANDE"],
        cpp={"commande.cpp": ["*commun", "produit", "commande/commande.cpp"],
             "commandechart.cpp": ["commande/commandechart.cpp"], "accueil.cpp": ["accueil"]},
        h={"commande.h": ["*commun", "produit", "commande/commande.h"],
           "commandechart.h": ["commande/commandechart.h"], "accueil.h": ["accueil"]},
        ui="commande"),
    # même chose que la version intégrée, mais chaque module dans son dossier (accueil/, produit/, commande/)
    "Accueil-Produit-Commande-Dossiers": dict(
        titre="MODULES ACCUEIL + PRODUIT + COMMANDE (un dossier par module)", barre="accueil produit commande",
        modules=["ACCUEIL", "PRODUIT", "COMMANDE"], dossier="Module-Accueil-Produit-Commande",
        cible=pathlib.Path.home() / "Desktop",
        cpp={"darsan3a.cpp": ["*commun"], "accueil/accueil.cpp": ["accueil"], "produit/produit.cpp": ["produit"],
             "commande/commande.cpp": ["commande/commande.cpp"],
             "commande/commandechart.cpp": ["commande/commandechart.cpp"]},
        h={"darsan3a.h": ["*commun"], "produit/produit.h": ["produit"], "commande/commande.h": ["commande/commande.h"],
           "commande/commandechart.h": ["commande/commandechart.h"], "accueil/accueil.h": ["accueil"]},
        ui="darsan3a"),
}


def fichiers(sources, ext):
    out = []
    for s in sources:
        if s == "*commun":
            out += [RACINE / f for f in (RACINE_CPP if ext == ".cpp" else RACINE_H)]
            for d in COMMUN:
                out += sorted((RACINE / d).glob("*" + ext))
            out += [RACINE / "arduino" / f for f in ARDUINO if f.endswith(ext)]
        elif s.endswith((".cpp", ".h")):
            out.append(RACINE / s)
        else:
            out += sorted((RACINE / s).glob("*" + ext))
    if ext == ".cpp":   # « using namespace Design; » au niveau du fichier : en dernier (sinon il déborde sur les suivants)
        out.sort(key=lambda f: 1 if re.search(r"^using namespace Design;", f.read_text(encoding="utf-8"), re.M) else 0)
    return out


INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"[^\n]*$', re.M)


def ordre_headers(liste):
    """headers dans l'ordre de leurs #include (un header avant ceux qui l'utilisent)"""
    par_nom = {h.name: h for h in liste}
    vus, out = set(), []
    def visiter(h):
        if h.name in vus:
            return
        vus.add(h.name)
        for inc in INCLUDE.findall(h.read_text(encoding="utf-8")):
            if inc in par_nom:
                visiter(par_nom[inc])
        out.append(h)
    for h in liste:
        visiter(h)
    return out


def nettoyer(texte, internes, ui):
    def inc(m):
        nom = m.group(1)
        if nom == "ui_mainwindow.h":
            return f'#include "ui_{ui}.h"'
        if nom in internes:
            return f"// (#include \"{nom}\" : dans ce fichier)"
        return m.group(0)
    texte = INCLUDE.sub(inc, texte)
    return re.sub(r"^\s*#\s*pragma\s+once\s*$", "", texte, flags=re.M)


# noms définis dans plusieurs fichiers (namespace anonyme) : renommés une fois réunis
CONFLITS = ["BAS", "GRIS", "HAUT", "MARGE", "ORANGE", "PAD", "Role", "TEAL", "TEXTE", "TRAIT",
            "compositionCourte", "normaliser"]


def niveaux(texte):
    """profondeur des accolades au début de chaque ligne (chaînes, caractères et commentaires ignorés)"""
    import bisect
    evts_pos, evts_prof = [0], [0]
    prof, i, n = 0, 0, len(texte)
    while i < n:
        c = texte[i]
        if texte.startswith("//", i):
            j = texte.find("\n", i)
            i = n if j < 0 else j
            continue
        if texte.startswith("/*", i):
            j = texte.find("*/", i + 2)
            i = n if j < 0 else j + 2
            continue
        m = re.match(r'R"([^(\s]*)\(', texte[i:i + 20]) if c == "R" else None
        if m:
            fin = ")" + m.group(1) + '"'
            j = texte.find(fin, i + m.end())
            i = n if j < 0 else j + len(fin)
            continue
        if c in "\"'":
            j = i + 1
            while j < n and texte[j] != c and texte[j] != "\n":
                j += 2 if texte[j] == "\\" else 1
            i = j + 1
            continue
        if c == "{":
            prof += 1
            evts_pos.append(i + 1); evts_prof.append(prof)
        elif c == "}":
            prof -= 1
            evts_pos.append(i + 1); evts_prof.append(prof)
        i += 1
    out, pos = [], 0
    for ligne in texte.split("\n"):
        k = bisect.bisect_right(evts_pos, pos) - 1
        out.append(evts_prof[k])
        pos += len(ligne) + 1
    return out


def isoler(texte, cle):
    """namespace anonyme (au premier niveau) -> namespace propre au fichier d'origine :
    plus de conflit de noms une fois les fichiers réunis"""
    lignes = texte.split("\n")
    prof = niveaux(texte)
    ns = "fichier_" + re.sub(r"\W", "_", cle)
    touche = False
    for k, l in enumerate(lignes):
        if prof[k] == 0 and re.match(r"^namespace\s*\{", l):
            lignes[k] = re.sub(r"^namespace\s*\{", f"namespace {ns} {{", l)
            touche = True
    if touche:   # noms en double entre fichiers réunis : suffixe propre au fichier
        bloc, dedans = [], False   # déclarations au premier niveau du namespace anonyme
        for k, l in enumerate(lignes):
            if prof[k] == 0:
                dedans = l.startswith(f"namespace {ns} ")
            elif dedans and prof[k] == 1 and re.match(
                    r"\s*(const|constexpr|static|inline|QColor|int|qreal|double|bool|QString|auto|enum|struct|class|"
                    r"void|QFont|QPixmap|QIcon|QStringList)\b", l) or (bloc and bloc[-1].rstrip().endswith(",")):
                bloc.append(l)
        bloc = "\n".join(bloc)
        cle_courte = re.sub(r"\W", "", pathlib.Path(cle).stem)
        for nom in CONFLITS:
            if re.search(r"\b%s\s*[\(\[{=;,]|\b(enum|struct|class)\s+%s\b" % (nom, nom), bloc):
                lignes = [re.sub(r"(?<![\w.:>])%s\b" % nom, f"{nom}_{cle_courte}", l) for l in lignes]
    texte = "\n".join(lignes)
    return f"namespace {ns} {{}}\nusing namespace {ns};\n" + texte if touche else texte


GARDES = {".cpp", ".h", ".ui", ".pro", ".qrc", ".txt"}


def base(chemin):
    return pathlib.PurePosixPath(chemin).name


def ecrire(chemin, texte):
    """n'écrit que si le contenu change (Qt Creator / make ne recompilent pas pour rien)"""
    chemin.parent.mkdir(parents=True, exist_ok=True)
    if chemin.exists() and chemin.read_text(encoding="utf-8") == texte:
        return
    chemin.write_text(texte, encoding="utf-8")


def fabriquer(nom, p):
    dest = p.get("cible", SORTIE) / p.get("dossier", f"Module-{nom}")
    nom_pro = p.get("dossier", f"Module-{nom}")
    if dest.exists():
        for f in dest.iterdir():
            if f.name == "build" or f.suffix in GARDES:
                continue
            shutil.rmtree(f) if f.is_dir() else f.unlink()
    dest.mkdir(parents=True, exist_ok=True)
    ui = p["ui"]
    tous_h = []
    for sortie, src in p["h"].items():
        tous_h += fichiers(src, ".h")
    internes = {h.name for h in tous_h} | {"mainwindow.h"}
    internes.discard("mainwindow.h")
    entete_projet = f"// {p['titre']} - Dar el san3aa : version autonome (style liquide)\n"

    # ---- headers ----
    # ordre global des #include ; un header va dans le fichier de sortie de ses dépendances les plus tardives
    sorties_h = list(p["h"])
    rang = {}
    contenu = {}   # fichier de sortie -> fichiers d'origine
    for k, (sortie, src) in enumerate(p["h"].items()):
        for h in fichiers(src, ".h"):
            rang.setdefault(h.name, k)
    tous = ordre_headers(tous_h)
    for h in tous:
        for inc in INCLUDE.findall(h.read_text(encoding="utf-8")):
            if inc in rang:
                rang[h.name] = max(rang[h.name], rang[inc])
    for k, sortie in enumerate(sorties_h):
        garde = "FUSION_" + re.sub(r"\W", "_", sortie.upper()) + "_DARSAN3A"
        morceaux = [entete_projet, f"#ifndef {garde}\n#define {garde}\n"]
        morceaux += [f'#include "{base(x)}"\n' for x in sorties_h[:k]]   # headers précédents
        for h in tous:
            if rang[h.name] != k:
                continue
            rel = h.relative_to(RACINE).as_posix()
            contenu.setdefault(sortie, []).append(rel)
            texte = nettoyer(h.read_text(encoding="utf-8"), internes, ui)
            if h.name == "modules.h":
                texte += f'\n#define DARSAN_MODULES "{p["barre"]}"\n'
            morceaux.append(f"\n// {'=' * 77}\n//  {rel}\n// {'=' * 77}\n{texte}\n")
        morceaux.append(f"#endif // {garde}\n")
        ecrire(dest / sortie, "".join(morceaux))
    principal_h = sorties_h[0]

    # mainwindow.h : à part, comme dans le modèle
    mw = nettoyer((RACINE / "mainwindow.h").read_text(encoding="utf-8"), internes, ui)
    mw = mw.replace("#define MAINWINDOW_H\n", "#define MAINWINDOW_H\n" + "".join(f'#include "{base(x)}"\n' for x in sorties_h), 1)
    ecrire(dest / "mainwindow.h", mw)

    # ---- sources ----
    for sortie, src in p["cpp"].items():
        morceaux = [entete_projet, "".join(f'#include "{base(h)}"\n' for h in sorties_h), '#include "mainwindow.h"\n',
                    f'#include "ui_{ui}.h"\n']
        for c in fichiers(src, ".cpp"):
            rel = c.relative_to(RACINE).as_posix()
            contenu.setdefault(sortie, []).append(rel)
            texte = nettoyer(c.read_text(encoding="utf-8"), internes | {"mainwindow.h"}, ui)
            texte = isoler(texte, rel)
            morceaux.append(f"\n// {'=' * 77}\n//  {rel}\n// {'=' * 77}\n{texte}\n")
        ecrire(dest / sortie, "".join(morceaux))

    # ---- interface, ressources ----
    u = (RACINE / "mainwindow.ui").read_text(encoding="utf-8")
    u = u.replace('<widget class="Fournisseurs" name="pageFournisseurs">', '<widget class="QWidget" name="pageFournisseurs">')
    u = re.sub(r"\s*<customwidget>\s*<class>Fournisseurs</class>.*?</customwidget>", "", u, flags=re.S)
    u = re.sub(r"\s*<customwidgets>\s*</customwidgets>", "", u)
    ecrire(dest / f"{ui}.ui", u)
    q = (RACINE / "resources.qrc").read_text(encoding="utf-8")
    q = re.sub(r"<file>langue/([^<]+)</file>", r'<file alias="langue/\1">traductions/\1</file>', q)
    ecrire(dest / f"resources_{ui}.qrc", q)
    for d in ["icons", "images", "fonts", "sounds", "sql"]:
        shutil.copytree(RACINE / d, dest / d)
    (dest / "traductions").mkdir()
    for t in (RACINE / "langue").glob("*.tsv"):
        shutil.copy2(t, dest / "traductions" / t.name)
    shutil.copytree(RACINE / "produit" / "libwebp", dest / "libwebp")
    shutil.copytree(RACINE / "arduino" / "Entree_Stock_Qt", dest / "Entree_Stock_Qt")
    shutil.copy2(RACINE / "icone_app.ico", dest / "icone_app.ico")

    # ---- projet Qt ----
    defs = " ".join("AVEC_" + m for m in p["modules"])
    dirs = sorted({str(pathlib.PurePosixPath(f).parent) for f in list(p["cpp"]) + sorties_h} - {"."})
    dossiers_inc = ("\n# un dossier par module\nINCLUDEPATH += " + " ".join("$$PWD/" + d for d in dirs) + "\n") if dirs else ""
    pro = f"""# {p['titre']} - Dar el san3aa : version autonome (style liquide)
# À ouvrir seul dans Qt Creator (kit Desktop Qt 6.7.3 MinGW 64-bit) ; voir LISEZMOI.txt
QT += widgets sql printsupport
QT += serialport     # Arduino : balance + capteur de couleur
QT += charts         # statistiques (graphiques)
QT += core-private gui-private   # export Excel (.xlsx)
QT += network        # e-mails, page de suivi, essayage IA
QT += multimedia     # sons

CONFIG += c++17
TARGET = {nom_pro.replace('-', '')}
DEFINES += {defs}
win32: LIBS += -ldwmapi
win32: QMAKE_CXXFLAGS += -Wa,-mbig-obj   # un seul gros fichier .cpp : objet « big-obj »
win32: RC_ICONS = icone_app.ico

SOURCES += \\
{"".join(f"    {c} \\\n" for c in p["cpp"]).rstrip(" \\\n")}

HEADERS += \\
{"".join(f"    {h} \\\n" for h in sorties_h + ["mainwindow.h"]).rstrip(" \\\n")}

FORMS += \\
    {ui}.ui

RESOURCES += \\
    resources_{ui}.qrc
{dossiers_inc}
# libwebp/ : décodeur d'images WebP (Google, licence BSD) pour l'essayage IA
INCLUDEPATH += $$PWD/libwebp
SOURCES += $$files($$PWD/libwebp/src/dec/*.c) \\
           $$files($$PWD/libwebp/src/dsp/*.c) \\
           $$files($$PWD/libwebp/src/utils/*.c)
"""
    ecrire(dest / f"{nom_pro}.pro", pro)

    lignes = [f"{p['titre']} - Dar el san3aa : version autonome (style liquide, SMS désactivés)", "",
              f"Pour exécuter : ouvrir {nom_pro}.pro dans Qt Creator (kit Desktop Qt 6.7.3 MinGW 64-bit),",
              "puis Exécuter. Le module s'ouvre directement (pas de page de connexion).",
              "La base Oracle (ODBC DS_Projet2A) doit être configurée comme pour le projet complet.", "",
              "Fichiers"]
    for f in list(p["cpp"]) + sorties_h:
        srcs = contenu.get(f, [])
        lignes.append(f"  {f}")
        lignes.append("      reprend : " + ", ".join(srcs))
    lignes += [f"  mainwindow.h".ljust(30) + "fenêtre de l'application",
               f"  {ui}.ui".ljust(30) + "interface : barre du haut + pages",
               f"  resources_{ui}.qrc".ljust(30) + "icônes, images, polices, sons, traductions",
               "  sql/".ljust(30) + "scripts Oracle",
               "  libwebp/".ljust(30) + "décodeur d'images WebP (bibliothèque)",
               "  Entree_Stock_Qt/".ljust(30) + "croquis Arduino de la balance",
               "", "Clés (cle_mail.txt) : lues dans le dossier du projet ou ses dossiers parents. Jamais sur GitHub."]
    ecrire(dest / "LISEZMOI.txt", "\n".join(lignes) + "\n")
    produits = set(p["cpp"]) | set(sorties_h) | {"mainwindow.h", f"{ui}.ui", f"resources_{ui}.qrc",
                                                  f"{nom_pro}.pro", "LISEZMOI.txt"}
    for f in dest.iterdir():
        if f.is_file() and f.suffix in GARDES and f.name not in produits:
            f.unlink()
    print("ok", dest.name)


def main():
    import sys
    noms = sys.argv[1:] or list(PROJETS)
    for nom in noms:
        fabriquer(nom, PROJETS[nom])


if __name__ == "__main__":
    main()
