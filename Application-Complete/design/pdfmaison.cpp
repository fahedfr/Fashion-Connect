// PDF « maison » : voir pdfmaison.h
#include "pdfmaison.h"

#include <QDate>
#include <QStringList>

namespace PdfMaison {

QString entete(const QString &titre, const QString &infos, const QString &sousTitre)
{
    const QString st = sousTitre.isEmpty() ? QString("Dar el san3aa  ·  Atelier de confection") : sousTitre;
    return QString(
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"14\" bgcolor=\"#13878A\"><tr>"
        "<td width=\"130\" valign=\"middle\"><img src=\":/icons/logo_blanc.png\" width=\"112\"></td>"
        "<td valign=\"middle\">"
        "<font color=\"#FFFFFF\" size=\"6\"><b>%1</b></font><br>"
        "<font color=\"#FFFFFF\" size=\"3\">%2</font><br>"
        "<font color=\"#D8ECE8\" size=\"2\">%3</font></td></tr></table>"
        "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#E2712B\" style=\"font-size:4px;\">&nbsp;</td></tr></table>"
        "<p></p>")
        .arg(titre.toHtmlEscaped(), st.toHtmlEscaped(), infos.toHtmlEscaped());
}

QString debutTableau(const QStringList &colonnes)
{
    QString h = "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"6\"><tr bgcolor=\"#13878A\">";
    for (const QString &c : colonnes)
        h += "<th align=\"left\"><font color=\"#FFFFFF\">" + c.toHtmlEscaped() + "</font></th>";
    return h + "</tr>";
}

QString fondLigne(int ligne) { return ligne % 2 ? "#F7F4EE" : "#FFFFFF"; }

QString pied()
{
    return QString("<p></p><table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr><td bgcolor=\"#EAE2D5\" style=\"font-size:1px;\">&nbsp;</td></tr></table>"
                   "<p><font color=\"#4B6461\" size=\"2\">Dar el san3aa  ·  %2  ·  édité le %1</font></p>")
        .arg(QDate::currentDate().toString("dd/MM/yyyy"), QString::fromUtf8("الصنعة عليك، والباقي علينا"));
}

}
