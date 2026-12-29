#include "pagepaiement.h"

#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QRegularExpression>

namespace {
const char *PAGE = R"PAGE(<!doctype html><html lang="fr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#13878A">
<title>Régler ma commande · Dar el San3aa</title>
<style>
@font-face{font-family:DS;font-weight:500;src:url(data:font/ttf;base64,{{REGULIER}})}
@font-face{font-family:DS;font-weight:800;src:url(data:font/ttf;base64,{{GRAS}})}
@font-face{font-family:PF;font-weight:700;src:url(data:font/ttf;base64,{{TITRE}})}
*{box-sizing:border-box;margin:0}
[hidden]{display:none!important}
body{background:#FAF6EF url(data:image/png;base64,{{FOND}}) 50% 0/96px;color:#16363A;font:500 16px/1.45 DS,system-ui,sans-serif;min-height:100dvh}
.barre{background:#13878A;border-bottom:3px solid #E2712B;color:#FFFDF8;padding:10px 16px}
.barre div{max-width:460px;margin:0 auto;display:flex;align-items:center;gap:12px}
.barre img{width:46px;height:46px;padding:5px;border-radius:50%;background:#0F6F74;border:2px solid #E2712B;object-fit:contain}
.barre b{font:700 19px/1.15 PF,Georgia,serif;display:block}
.barre span{font-size:13px;color:#D9F1EB}
.couture{height:18px;background:#FFFDF8;border-bottom:1px solid #EAE2D5;position:relative}
.couture:after{content:"";position:absolute;left:0;right:0;top:8px;border-top:1.5px dashed #DDB99B}
main{max-width:492px;margin:0 auto;padding:20px 16px 32px}
header h1{font:700 27px/1.15 PF,Georgia,serif;color:#13878A;margin-bottom:4px;text-wrap:balance}
header p{color:#4B6461}
.fiche{background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;padding:16px;margin-top:16px}
fieldset{border:0;padding:0;display:grid;grid-template-columns:1fr 1fr;gap:8px}
legend{padding:0;margin-bottom:10px;font-weight:800;color:#13878A}
.m{position:relative}
.m input{position:absolute;inset:0;width:100%;height:100%;opacity:0;cursor:pointer}
.m span{display:flex;align-items:center;min-height:50px;padding:8px 14px;border-radius:12px;background:#FAF6EF;border:1.5px solid #EAE2D5;line-height:1.2}
.m input:checked+span{background:#13878A;border-color:#13878A;color:#FFFDF8;font-weight:800}
.m input:focus-visible+span,.rond:focus-visible,button:focus-visible{outline:3px solid #E2712B;outline-offset:2px}
.m input:disabled+span{color:#6D7F7C;background:#F3EDE3}
#zoneRef{margin-top:14px}
#zoneRef label{display:block;margin-bottom:5px}
#ref{width:100%;height:50px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF;color:#16363A;font:inherit;padding:0 14px}
#ref:focus{outline:3px solid #9ED6CD;border-color:#13878A}
#aide{color:#4B6461;font-size:14px;margin-top:10px}
#scene{position:relative;height:376px;margin-top:16px;border-radius:16px;background:#F3EDE3;border:1px solid #EAE2D5;overflow:hidden;transition:height .5s cubic-bezier(.2,.8,.2,1);touch-action:pan-y}
#scene.fini{height:566px}
.bas{position:absolute;left:50%;width:min(100%,420px);transform:translateX(-50%);bottom:0;height:188px}
.arriere{position:absolute;left:7%;right:7%;top:0;height:60px;border-radius:18px;background:linear-gradient(#1B8C90,#0B5A5E);border:1px solid #3FA6A8}
.arriere:after{content:"";position:absolute;left:9%;right:9%;top:11px;height:16px;border-radius:7px;background:#063236}
.fenetre{position:absolute;left:0;right:0;top:0;bottom:164px;overflow:hidden}
#carte{position:absolute;left:50%;bottom:4px;width:264px;height:164px;margin-left:-132px;border-radius:16px;overflow:hidden;color:#0B3B40;padding:14px 18px;background:repeating-radial-gradient(circle at 92% 108%,transparent 0 16px,#ffffff38 16px 17.2px),linear-gradient(135deg,#8FE6D2,#2FA9A4 45%,#0B4F56);box-shadow:0 10px 22px #16363A33;transform:rotate(-5deg);will-change:transform}
#carte b{font-weight:800;font-size:20px;display:block}
#carte i{display:block;width:36px;height:27px;border-radius:6px;margin:12px 0 14px;background:linear-gradient(135deg,#F8E2B4,#CF9A4A);border:1px solid #9C6E2C}
#carte small{display:block;font-size:13px;font-weight:800}
#carte em{display:block;font-style:normal;font-weight:800;color:#fff;font-size:16px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#papier{position:absolute;left:50%;bottom:0;width:260px;height:380px;margin-left:-130px}
#rondEtat{position:absolute;left:50%;top:78px;width:84px;height:84px;margin-left:-42px;opacity:0;transition:opacity .25s}
#rondEtat circle{fill:none;stroke:#13878A;stroke-width:5;stroke-linecap:round;stroke-dasharray:70 170;transform-origin:42px 42px;animation:tourne .8s linear infinite}
#rondEtat path{fill:none;stroke:#13878A;stroke-width:5;stroke-linecap:round;stroke-linejoin:round;stroke-dasharray:50;stroke-dashoffset:50}
#rondEtat.vu{opacity:1}
#rondEtat.ok circle{animation:none;stroke-dasharray:240 0;transition:stroke-dasharray .35s}
#rondEtat.ok path{stroke-dashoffset:0;transition:stroke-dashoffset .3s .15s}
@keyframes tourne{to{transform:rotate(360deg)}}
.facade{position:absolute;left:4%;right:4%;top:24px;height:148px;border-radius:28px;background:linear-gradient(#1E9396,#13878A 12%,#0F6F74);border:1px solid #4FB3B4}
.facade:before{content:"";position:absolute;left:50%;top:11px;width:54px;height:5px;margin-left:-27px;border-radius:3px;background:#E2712B}
.fini .facade:before{background:#C4ECE2}
#piste{position:absolute;left:18px;right:18px;top:28px;height:92px;border-radius:46px;background:#FFFDF8;border:2px solid #0B5A5E;overflow:hidden}
#plein{position:absolute;left:4px;top:4px;bottom:4px;width:80px;border-radius:42px;background:linear-gradient(90deg,#E2F3EE,#C4ECE2)}
.fini #plein{background:#C4ECE2}
#texte{position:absolute;inset:0;padding:0 14px 0 92px;display:flex;align-items:center;justify-content:center;text-align:center;font-weight:800;font-size:17px;line-height:1.2;color:#16363A}
.attend #texte{padding:0 92px 0 14px}
.fini #texte{color:#0B5A5C;padding:0 86px 0 8px;font-size:15px;white-space:nowrap}
.direct{transition:none!important}
.rond{position:absolute;left:4px;top:4px;width:80px;height:80px;border-radius:50%;border:0;padding:0;cursor:grab;touch-action:none;background:#E2712B;display:grid;place-items:center}
.fini .rond{background:#13878A;cursor:default}
.rond[aria-disabled=true]{background:#CFC4B2;cursor:not-allowed}
.rond svg{width:34px;height:34px;fill:none;stroke:#fff;stroke-width:3.4;stroke-linecap:round;stroke-linejoin:round}
.retour #carte,.retour .rond,.retour #plein{transition:all .35s cubic-bezier(.2,.8,.2,1)}
#message{margin-top:14px;min-height:24px}
#message.erreur{color:#B4432F;font-weight:800}
#changer{margin-top:12px;min-height:46px;padding:0 18px;border-radius:12px;border:1.5px solid #EAE2D5;background:#FFFDF8;color:#13878A;font:inherit;font-weight:800;cursor:pointer}
@media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style></head>)PAGE"
R"PAGE(<body><div class="barre"><div><img src="data:image/png;base64,{{LOGO}}" alt=""><p><b>Dar el San3aa</b><span>Atelier de confection</span></p></div></div><div class="couture"></div><main>
<header><h1 id="titre"></h1><p id="sous"></p></header>
<form id="choix" class="fiche" onsubmit="return false">
<fieldset><legend>Comment voulez-vous payer ?</legend><div id="modes" style="display:contents"></div></fieldset>
<div id="zoneRef" hidden><label for="ref" id="labelRef"></label><input id="ref" maxlength="60" autocomplete="off"></div>
<p id="aide" hidden></p>
</form>
<div id="scene">
<div class="bas"><div class="arriere"></div></div>
<svg id="rondEtat" viewBox="0 0 84 84" aria-hidden="true"><circle cx="42" cy="42" r="38"/><path d="M27 43l11 11 20-23"/></svg>
<div class="fenetre"><div id="carte"><b>Dar el San3aa</b><i></i><small id="cCmd"></small><em id="cNom"></em></div><canvas id="papier" hidden></canvas></div>
<div class="bas"><div class="facade"><div id="piste"><div id="plein"></div><div id="texte"></div>
<div class="rond" id="rond" role="slider" tabindex="0" aria-label="Glisser pour payer" aria-valuemin="0" aria-valuemax="100" aria-valuenow="0"><svg viewBox="0 0 34 34"><path id="signe" d="M7 17h20M19 9l8 8-8 8"/></svg></div>
</div></div></div></div>
<p id="message" role="status"></p><button id="changer" type="button" hidden>Changer de moyen de paiement</button>
</main>)PAGE"
R"PAGE(<script>
const D={{DONNEES}},$=i=>document.getElementById(i),scene=$('scene'),rond=$('rond'),piste=$('piste');
const calme=matchMedia('(prefers-reduced-motion:reduce)').matches;
const AIDE={'Espèces':'À remettre au livreur ou à la boutique.','Chèque':'À remettre au livreur ou à la boutique.','Virement bancaire':'Faites le virement depuis votre banque, puis indiquez sa référence.','Carte bancaire / e-dinar':'Sur le terminal de la boutique. Aucun numéro de carte n’est demandé ici.'};
const REF={'Chèque':'N° du chèque et banque','Virement bancaire':'Référence du virement'};
$('titre').textContent=D.paye?'Commande '+D.commande+' payée':'Régler la commande '+D.commande;
$('sous').textContent=D.client+' · '+D.total+' DT TTC';$('cCmd').textContent=D.commande;$('cNom').textContent=D.client;
let mode='',pos=0,occupe=false;
D.modes.forEach(m=>{const l=document.createElement('label');l.className='m';const i=document.createElement('input');i.type='radio';i.name='mode';i.value=m;
 const s=document.createElement('span');s.textContent=m.replace('e-dinar','e‑dinar');if(m==='Espèces'&&!D.especes){i.disabled=true;s.textContent='Espèces : jusqu’à '+D.seuil+' DT'}
 i.onchange=()=>{mode=m;$('zoneRef').hidden=!REF[m];$('labelRef').textContent=REF[m]||'';$('ref').value='';$('aide').hidden=false;$('aide').textContent=AIDE[m]||'';maj()};l.append(i,s);$('modes').append(l)});
$('ref').oninput=maj;
const pret=()=>mode&&(!REF[mode]||$('ref').value.trim().length>=4);
const course=()=>piste.clientWidth-88;
function maj(){rond.setAttribute('aria-disabled',!pret());if(!occupe)$('texte').textContent=!mode?'Choisissez un moyen de paiement':!pret()?'Indiquez la référence':'Glissez pour payer '+D.total+' DT'}
function place(x){pos=Math.max(0,Math.min(1,x));rond.style.transform='translateX('+pos*course()+'px)';$('plein').style.width=80+pos*course()+'px';
 $('texte').style.opacity=occupe?1:Math.max(0,1-pos*2.6);const g=pos*pos*(3-2*pos);$('carte').style.transform='translateY('+g*190+'px) rotate('+-5*Math.max(0,1-g*2.6)+'deg)';rond.setAttribute('aria-valuenow',Math.round(pos*100))}
function lache(){scene.classList.add('retour');place(0);setTimeout(()=>scene.classList.remove('retour'),380)}
let depart=null;
rond.onpointerdown=e=>{if(occupe)return;if(!pret()){dire(mode?'Indiquez d’abord la référence.':'Choisissez d’abord un moyen de paiement.',1);return}
 dire('');depart=e.clientX-pos*course();rond.setPointerCapture(e.pointerId)};
rond.onpointermove=e=>{if(depart!==null)place((e.clientX-depart)/course())};
rond.onpointerup=rond.onpointercancel=()=>{if(depart===null)return;depart=null;pos>.9?payer():lache()};
rond.onkeydown=e=>{if(occupe)return;if(e.key==='ArrowRight'||e.key==='ArrowLeft'){e.preventDefault();if(!pret()){dire('Choisissez d’abord un moyen de paiement.',1);return}place(pos+(e.key==='ArrowRight'?.1:-.1));if(pos>=.99)payer()}};
function dire(t,err){$('message').textContent=t;$('message').className=err?'erreur':''}
const pause=ms=>new Promise(r=>setTimeout(r,calme?0:ms));
async function payer(){occupe=true;place(1);scene.classList.add('attend');$('texte').textContent='Traitement…';$('rondEtat').classList.add('vu');
 const ref=REF[mode]?$('ref').value.trim():'';let rep='';
 try{const a=fetch(D.adresse+'/choisir',{method:'POST',body:JSON.stringify({mode,reference:ref})});await pause(900);rep=await(await a).text()}catch(e){rep='Pas de connexion avec la boutique. Vérifiez le Wi-Fi puis réessayez.'}
 if(rep!=='OK'){occupe=false;scene.classList.remove('attend');$('rondEtat').classList.remove('vu');lache();maj();dire(rep,1);return}
 $('rondEtat').classList.add('ok');await pause(750);$('rondEtat').classList.remove('vu');montrer(ref?mode+' · '+ref:mode,true)}
function montrer(choix,anime){const occupe0=occupe;occupe=true;$('choix').hidden=true;place(1);$('carte').hidden=true;scene.classList.remove('attend');scene.classList.toggle('direct',!anime||!occupe0);scene.classList.add('fini');
 $('signe').setAttribute('d','M8 18l6 6 12-14');rond.setAttribute('aria-disabled','false');rond.tabIndex=-1;
 $('texte').textContent=(D.paye?'Payé · ':'Confirmé · ')+D.total+' DT';
 dire(D.paye?'Merci ! Votre paiement est bien reçu.':'Merci ! La boutique est prévenue : '+choix+'. Votre reçu « Payé » arrive par e-mail dès que le paiement est encaissé.');
 $('changer').hidden=D.paye;$('papier').hidden=false;imprimer(feuille(choix),anime&&!calme)}
$('changer').onclick=()=>{occupe=false;$('choix').hidden=false;$('carte').hidden=false;$('papier').hidden=true;scene.classList.remove('fini');$('rondEtat').classList.remove('ok');
 $('signe').setAttribute('d','M7 17h20M19 9l8 8-8 8');rond.tabIndex=0;$('changer').hidden=true;dire('');lache();maj()};
// ---- reçu : dessiné à plat, puis enroulé bande par bande sur un cylindre ----
const L=224,H=332,K=3;
function feuille(choix){const c=document.createElement('canvas');c.width=L*K;c.height=H*K;const g=c.getContext('2d');g.scale(K,K);g.fillStyle='#FFFDF8';g.fillRect(0,0,L,H);g.translate(0,14);
 const t=(s,x,y,px,w,col,al,max)=>{g.fillStyle=col;g.textAlign=al;do g.font=w+' '+px+'px DS,sans-serif';while(g.measureText(s).width>max&&--px>9);while(g.measureText(s).width>max&&s.length>2)s=s.slice(0,-2)+'…';g.fillText(s,x,y)};
 const trait=y=>{g.strokeStyle='#B9AE9B';g.setLineDash([4,3]);g.beginPath();g.moveTo(18,y);g.lineTo(L-18,y);g.stroke()};
 t('Dar el San3aa',L/2,55,21,800,'#16363A','center',188);t((D.facture||D.commande)+' · '+D.date,L/2,74,12,500,'#5D6E6C','center',188);trait(87);
 const n=D.lignes.length>3?2:D.lignes.length;let y=108;for(let i=0;i<n;i++,y+=22){t(D.lignes[i][0],18,y,13,500,'#16363A','left',112);t(D.lignes[i][1],L-18,y,13,800,'#16363A','right',74)}
 if(n<D.lignes.length)t('+ '+(D.lignes.length-n)+' autres articles',18,y,12,500,'#5D6E6C','left',188);
 trait(166);t('Total TTC',18,193,13,800,'#16363A','left',70);t(D.total+' DT',L-18,195,20,800,'#16363A','right',118);
 t(choix.split(' · ')[0],18,220,12,500,'#5D6E6C','left',100);g.fillStyle=D.paye?'#BDEFE2':'#FBE0BE';g.beginPath();g.roundRect?g.roundRect(L-104,205,86,22,5):g.rect(L-104,205,86,22);g.fill();
 t(D.paye?'PAYÉ':'À ENCAISSER',L-61,220,11,800,D.paye?'#0B5A5C':'#8A4310','center',80);
 let s=2166136261;for(const ch of D.commande)s=Math.imul(s^ch.charCodeAt(0),16777619)>>>0;g.fillStyle='#16363A';
 for(let x=18;x<L-21;){s=(Math.imul(s,1664525)+1013904223)>>>0;const e=1+(s>>>28)%3;g.fillRect(x,240,e,36);x+=e+1+(s>>>24)%3}
 t(D.commande,L/2,291,11,500,'#5D6E6C','center',188);return c}
function papier(g,f,sorti,angle,pli){const r=20,arc=Math.min(sorti,r*angle),plat=sorti-arc,G=K;g.setTransform(1,0,0,1,0,0);g.clearRect(0,0,260*G,380*G);g.setTransform(G,pli*G,0,G,130*G,376*G);
 g.fillStyle='rgba(22,54,58,.035)';for(let i=1;i<=9;i++)g.fillRect(-L/2-i,-sorti+arc*.7-i+5,L+2*i,sorti+i);
 if(plat>0){g.drawImage(f,0,arc*K,L*K,Math.min(plat+4,H-arc)*K,-L/2,-plat,L,Math.min(plat+4,H-arc));let v=g.createLinearGradient(-L/2,0,L/2,0);v.addColorStop(0,'#3C2A142E');v.addColorStop(.16,'#3C2A1400');v.addColorStop(.8,'#3C2A1400');v.addColorStop(1,'#3C2A143C');g.fillStyle=v;g.fillRect(-L/2,-plat,L,plat+4);
  v=g.createLinearGradient(0,-26,0,0);v.addColorStop(0,'#14141400');v.addColorStop(1,'#1414146E');g.fillStyle=v;g.fillRect(-L/2,-Math.min(26,plat),L,Math.min(26,plat)+4)}
 for(let s=0;s<arc;s+=.5){const a=s/r,y=plat+r*Math.sin(a),dos=a>Math.PI/2,w=L*(1+.055*(1-Math.cos(a))/2);
  if(dos){g.fillStyle='#F4EDDF';g.fillRect(-w/2,-y-.5,w,1.3)}else g.drawImage(f,0,Math.max(0,(arc-s)*K-K),L*K,K,-w/2,-y-.5,w,1.3);
  const o=dos?.28*Math.max(0,1-(a-Math.PI/2)/.9):.3*Math.pow(a/(Math.PI/2),2);g.fillStyle='rgba(60,42,20,'+o+')';g.fillRect(-w/2,-y-.5,w,1.3)}
 if(arc>r*Math.PI/2){const y=plat+r*Math.sin(arc/r),o=g.createLinearGradient(0,-y,0,-y+12);o.addColorStop(0,'#3C2A145A');o.addColorStop(1,'#3C2A1400');g.fillStyle=o;g.fillRect(-L/2,-y+.8,L,12)}}
let tour=0;
function imprimer(f,anime){const c=$('papier');c.width=260*K;c.height=380*K;const g=c.getContext('2d'),moi=++tour;if(!anime){papier(g,f,H-6,2.45,.018);return}
 const t0=performance.now(),fr=x=>1-Math.pow(1-Math.max(0,Math.min(1,x)),3);
 (function pas(n){if(moi!==tour||c.hidden)return;const t=(n-t0)/1000,x=.52*fr(t/.8)+.48*fr((t-1.15)/.95),b=t<2.1?Math.sin(t*7.5):Math.exp(-3.2*(t-2.1))*Math.cos(11*(t-2.1))*Math.sin(15.75);
  papier(g,f,8+x*(H-14),2.45+.28*b,.018+.016*b);if(t<4)requestAnimationFrame(pas)})(t0)}
maj();document.fonts.ready.then(()=>{if(D.paye)montrer(D.mode||'Réglé',true);else if(D.annonce)montrer(D.annonce,true)});
</script></body></html>
)PAGE";

QString nombre(double v, int decimales) { return QLocale(QLocale::French).toString(v, 'f', decimales); }

QByteArray fichier64(const QString &chemin)
{
    QFile f(chemin);
    return f.open(QIODevice::ReadOnly) ? f.readAll().toBase64() : QByteArray();
}

QByteArray png64(const QImage &im)
{
    QByteArray b;
    QBuffer tampon(&b);
    tampon.open(QIODevice::WriteOnly);
    im.save(&tampon, "PNG");
    return b.toBase64();
}

// polices et images de l'application, écrites dans la page (elle marche sans autre fichier)
struct Ressources { QByteArray regulier, gras, titre, fond, logo; };
const Ressources &ressources()
{
    static const Ressources r{fichier64(":/fonts/dsmanrope_regular.ttf"), fichier64(":/fonts/manrope_extrabold.ttf"),
                              fichier64(":/fonts/dsplayfair_bold.ttf"),
                              png64(QImage(":/icons/fond.png").copy(912, 0, 96, 96)),       // un carreau du zellige
                              png64(QImage(":/icons/embleme_clair.png").scaled(120, 114, Qt::KeepAspectRatio, Qt::SmoothTransformation))};
    return r;
}
} // namespace

QStringList PagePaiement::modes()
{
    return {"Espèces", "Chèque", "Virement bancaire", "Carte bancaire / e-dinar"};   // mêmes noms que modesPaiement()
}

QString PagePaiement::html(const DonneesRecu &d, const QString &adresse, const QString &annonce, double seuilEspeces)
{
    QJsonArray lignes;
    for (const auto &l : d.lignes) lignes.append(QJsonArray{l.first, l.second});
    const QJsonObject o{{"client", d.client}, {"commande", d.commande}, {"facture", d.facture}, {"mode", d.mode},
                        {"total", nombre(d.total, 3)}, {"date", d.date.toString("dd/MM/yyyy")}, {"lignes", lignes},
                        {"paye", d.paye()}, {"annonce", annonce}, {"adresse", adresse},
                        {"modes", QJsonArray::fromStringList(modes())}, {"especes", d.total <= seuilEspeces},
                        {"seuil", nombre(seuilEspeces, 0)}};
    QByteArray donnees = QJsonDocument(o).toJson(QJsonDocument::Compact);
    donnees.replace("<", "\\u003c");                         // un nom de client ne peut pas fermer le <script>
    const Ressources &r = ressources();
    QByteArray page(PAGE);
    page.replace("{{REGULIER}}", r.regulier).replace("{{GRAS}}", r.gras).replace("{{TITRE}}", r.titre).replace("{{FOND}}", r.fond).replace("{{LOGO}}", r.logo).replace("{{DONNEES}}", donnees);
    return QString::fromUtf8(page);
}

QString PagePaiement::lireChoix(const QByteArray &json, double total, double seuilEspeces, QString *choix)
{
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    const QString mode = o.value("mode").toString();
    QString ref = o.value("reference").toString();
    ref.replace(QRegularExpression("[\\p{C}|]"), " ");      // « | » et retours à la ligne : séparateurs de l'historique
    ref = ref.simplified().left(60);
    if (!modes().contains(mode)) return "Choisissez un moyen de paiement.";
    if (mode == "Espèces" && total > seuilEspeces)
        return QString("En espèces, le maximum est de %1 DT. Choisissez un autre moyen de paiement.").arg(nombre(seuilEspeces, 0));
    const bool avecRef = mode == "Chèque" || mode.startsWith("Virement");
    if (avecRef && ref.size() < 4) return "Indiquez la référence du paiement.";
    if (choix) *choix = avecRef ? mode + " · " + ref : mode;
    return QString();
}

// =============================================================================
//  PAGES DU LIVREUR
// =============================================================================
namespace {
const char *STYLE_LIVREUR = R"CSS(
*{box-sizing:border-box;margin:0}
[hidden]{display:none!important}
body{color:#16363A;font:500 16px/1.45 DS,system-ui,sans-serif;min-height:100dvh}
.barre{background:#13878A;border-bottom:3px solid #E2712B;color:#FFFDF8;padding:10px 16px}
.barre div{max-width:460px;margin:0 auto;display:flex;align-items:center;gap:12px}
.barre img{width:46px;height:46px;padding:5px;border-radius:50%;background:#0F6F74;border:2px solid #E2712B;object-fit:contain}
.barre b{font:700 19px/1.15 PF,Georgia,serif;display:block}
.barre span{font-size:13px;color:#D9F1EB}
.couture{height:18px;background:#FFFDF8;border-bottom:1px solid #EAE2D5;position:relative}
.couture:after{content:"";position:absolute;left:0;right:0;top:8px;border-top:1.5px dashed #DDB99B}
main{max-width:492px;margin:0 auto;padding:20px 16px 32px}
h1{font:700 27px/1.15 PF,Georgia,serif;color:#13878A;margin-bottom:4px;text-wrap:balance}
.sous{color:#4B6461}
.fiche{display:block;background:#FFFDF8;border:1px solid #EAE2D5;border-radius:16px;padding:16px;margin-top:16px;color:inherit;text-decoration:none}
.fiche h2{font:800 17px/1.3 DS,sans-serif;color:#13878A}
.ligne{display:flex;justify-content:space-between;gap:12px;padding:8px 0;border-bottom:1px solid #EAE2D5}
.ligne:first-child{padding-top:0}
.montant{margin-top:12px;border-radius:12px;padding:12px 14px;text-align:center;font-weight:800;font-size:19px;background:#F6EACB;color:#8A4310}
.montant.ok,.info{background:#C4ECE2;color:#0B5A5C}
.info{margin-top:16px;border-radius:12px;padding:14px 16px;font-weight:800}
label,.titre{display:block;font-weight:800;margin:16px 0 6px}
.fiche>label:first-child{margin-top:0}
input,select,textarea{display:block;width:100%;min-height:50px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF;color:#16363A;font:inherit;padding:10px 14px}
input:focus,select:focus,textarea:focus{outline:3px solid #9ED6CD;border-color:#13878A}
.coche{position:relative;margin:12px 0 0}
.coche input{position:absolute;inset:0;height:100%;opacity:0;cursor:pointer}
.coche span{display:flex;align-items:center;gap:12px;min-height:54px;padding:10px 14px;border-radius:12px;border:1.5px solid #D8CDBB;background:#FAF6EF}
.coche i{flex:none;width:26px;height:26px;border-radius:8px;border:2px solid #B9AD99;background:#FFFDF8}
.coche input:checked+span{background:#C4ECE2;border-color:#13878A;color:#0B5A5C}
.coche input:checked+span i{border-color:#13878A;background:#13878A url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='white' stroke-width='4' stroke-linecap='round' stroke-linejoin='round'%3E%3Cpath d='M5 13l4 4 10-10'/%3E%3C/svg%3E")}
.coche input:focus-visible+span,button:focus-visible,a:focus-visible,summary:focus-visible{outline:3px solid #E2712B;outline-offset:2px}
.tete{display:flex;justify-content:space-between;align-items:center;margin:16px 0 6px}
.tete b{font-weight:800}
.lien,summary{border:0;background:none;color:#13878A;font:800 15px DS,sans-serif;padding:10px 0;cursor:pointer}
canvas{display:block;width:100%;aspect-ratio:5/2;border:2px dashed #DDB99B;border-radius:12px;background:#fff;touch-action:none;cursor:crosshair}
details{margin-top:6px}
#message{color:#B4432F;font-weight:800;margin-top:10px}
#message:empty{display:none}
#ok{width:100%;min-height:56px;margin-top:14px;border:0;border-radius:12px;background:#13878A;color:#FFFDF8;font:800 17px DS,sans-serif;cursor:pointer}
#ok:disabled{background:#8FB9B8;cursor:default}
)CSS";

const char *SCRIPT_LIVREUR = R"JS(
const $=i=>document.getElementById(i),c=$('sig'),x=c.getContext('2d'),ok=$('ok');let trace=false,vide=true;
x.lineWidth=5;x.lineCap=x.lineJoin='round';x.strokeStyle='#0B2E4F';
const pos=e=>{const r=c.getBoundingClientRect();return[(e.clientX-r.left)*c.width/r.width,(e.clientY-r.top)*c.height/r.height]};
c.onpointerdown=e=>{c.setPointerCapture(e.pointerId);trace=true;x.beginPath();x.moveTo(...pos(e))};
c.onpointermove=e=>{if(!trace)return;x.lineTo(...pos(e));x.stroke();vide=false;$('eff').hidden=false;$('message').textContent=''};
c.onpointerup=c.onpointercancel=()=>{trace=false};
$('eff').onclick=()=>{x.clearRect(0,0,c.width,c.height);vide=true;$('eff').hidden=true};
const paye=$('paye'),v=i=>$(i)?$(i).value.trim():'';
function maj(){if(!paye)return;const m=$('mode').value;$('zp').hidden=!paye.checked;
 $('zRef').hidden=m==='Espèces';$('zIde').hidden=!(m==='Espèces'&&GRAND)}
if(paye){paye.onchange=maj;$('mode').onchange=maj;maj()}
const non=(t,e)=>{$('message').textContent=t;if(e)e.focus()};
ok.onclick=async()=>{
 if(!v('recu'))return non('Indiquez le nom de la personne qui reçoit le colis.',$('recu'));
 if(paye&&paye.checked&&!$('zRef').hidden&&!v('ref'))return non('Indiquez la référence du paiement.',$('ref'));
 if(vide)return non('Le client doit signer avant de valider.');
 ok.disabled=true;ok.textContent='Envoi…';$('message').textContent='';
 let t;try{const r=await fetch(location.pathname,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({
  recu:v('recu'),reserves:v('res'),paye:!!(paye&&paye.checked),mode:v('mode'),reference:v('ref'),identite:v('ide'),signature:c.toDataURL('image/png')})});
  t=await r.text()}catch(e){t='Connexion impossible, réessayez.'}
 if(t==='OK'){location.href=RETOUR+'?ok=1';return}
 non(t);ok.disabled=false;ok.textContent='Valider la livraison'};
)JS";
} // namespace

QString PagePaiement::entete(const QString &titre, const QString &sousTitre)
{
    const Ressources &r = ressources();
    return QStringLiteral("<!doctype html><html lang=\"fr\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" "
                          "content=\"width=device-width,initial-scale=1\"><meta name=\"theme-color\" content=\"#13878A\"><title>")
           + titre.toHtmlEscaped() + " · Dar el San3aa</title><style>"
           + "@font-face{font-family:DS;font-weight:500;src:url(data:font/ttf;base64," + QString::fromLatin1(r.regulier) + ")}"
           + "@font-face{font-family:DS;font-weight:800;src:url(data:font/ttf;base64," + QString::fromLatin1(r.gras) + ")}"
           + "@font-face{font-family:PF;font-weight:700;src:url(data:font/ttf;base64," + QString::fromLatin1(r.titre) + ")}"
           + "body{background:#FAF6EF url(data:image/png;base64," + QString::fromLatin1(r.fond) + ") 50% 0/96px}"
           + QString::fromUtf8(STYLE_LIVREUR) + "</style></head><body><div class=\"barre\"><div><img src=\"data:image/png;base64,"
           + QString::fromLatin1(r.logo) + "\" alt=\"\"><p><b>Dar el San3aa</b><span>Livraison</span></p></div></div>"
             "<div class=\"couture\"></div><main><h1>" + titre.toHtmlEscaped() + "</h1><p class=\"sous\">"
           + sousTitre.toHtmlEscaped() + "</p>";
}

QString PagePaiement::livraison(const DonneesRecu &d, const QString &adresse, const QString &retour, const QStringList &modes,
                                const QString &modePrevu, double seuilEspeces)
{
    const bool aEncaisser = d.paiement == QStringLiteral("En attente");
    const QString total = QLocale(QLocale::French).toString(d.total, 'f', 3) + " DT";
    QString h = entete("Livraison " + d.commande, d.client + " · " + adresse) + "<section class=\"fiche\">";
    for (const auto &l : d.lignes) {                       // « Robe × 2 »
        const qsizetype i = l.first.lastIndexOf(QStringLiteral(" × "));
        h += "<div class=\"ligne\"><span>" + l.first.left(i).toHtmlEscaped() + "</span><b>" + l.first.mid(i + 1).toHtmlEscaped() + "</b></div>";
    }
    if (!aEncaisser) {
        h += "<p class=\"montant ok\">" + d.paiement.toHtmlEscaped() + " : rien à encaisser</p>";
    } else {
        QString options;
        for (const QString &m : modes)
            options += QString("<option%1>%2</option>").arg(m == modePrevu ? " selected" : "", m.toHtmlEscaped());
        h += "<p class=\"montant\">À encaisser : " + total + "</p>"
             "<label class=\"coche\"><input type=\"checkbox\" id=\"paye\"><span><i></i>J'ai encaissé l'argent</span></label>"
             "<div id=\"zp\" hidden><label for=\"mode\">Payé par</label><select id=\"mode\">" + options + "</select>"
             "<div id=\"zRef\"><label for=\"ref\">N° et banque</label><input id=\"ref\" autocomplete=\"off\"></div>"
             "<div id=\"zIde\"><label for=\"ide\">CIN ou MF du payeur</label><input id=\"ide\" autocomplete=\"off\"></div></div>";
    }
    h += "</section><section class=\"fiche\"><label for=\"recu\">Reçu par</label><input id=\"recu\" autocomplete=\"off\" value=\""
         + d.client.toHtmlEscaped() + "\">"
         "<div class=\"tete\"><b>Signature du client</b><button type=\"button\" class=\"lien\" id=\"eff\" hidden>Effacer</button></div>"
         "<canvas id=\"sig\" width=\"600\" height=\"240\"></canvas>"
         "<details><summary>Signaler un problème</summary><textarea id=\"res\" rows=\"2\" aria-label=\"Problème\" "
         "placeholder=\"Colis abîmé, paquet manquant…\"></textarea></details>"
         "<p id=\"message\" role=\"alert\"></p><button type=\"button\" id=\"ok\">Valider la livraison</button></section></main><script>"
         "const RETOUR=" + QString("\"%1\"").arg(retour) + ",GRAND=" + (d.total > seuilEspeces ? "true" : "false") + ";"
         + QString::fromUtf8(SCRIPT_LIVREUR) + "</script></body></html>";
    return h;
}

// =============================================================================
//  CACHET ET SIGNATURE DU CLIENT : l'image choisie tombe dans le bouton, une bosse la transporte
//  jusqu'au bout pendant l'envoi (le % est le vrai envoi), puis le bouton se remplit et devient « Signature envoyée »
// =============================================================================
QString PagePaiement::polices(const QString &texte, const QString &titre)
{
    const Ressources &r = ressources();
    auto une = [](const QString &nom, const char *poids, const QByteArray &ttf) {
        return "@font-face{font-family:'" + nom + "';font-weight:" + poids + ";src:url(data:font/ttf;base64,"
               + QString::fromLatin1(ttf) + ")}";
    };
    return une(texte, "400", r.regulier) + une(texte, "700", r.gras) + une(titre, "700", r.titre);
}

static const char *PAGE_SIGNATURE = R"HTML(
<style>
.sg{position:relative;margin-top:6px;text-align:center;-webkit-tap-highlight-color:transparent}
.sg input{position:absolute;width:1px;height:1px;opacity:0;pointer-events:none}
.sg svg{display:block;width:100%;max-width:360px;margin:0 auto;overflow:visible;cursor:pointer;outline:none;touch-action:manipulation}
.sg svg:focus-visible #sgForme{stroke:#E2712B;stroke-width:2.5}
.sg text{font-family:'DS Manrope','Segoe UI',Roboto,Arial,sans-serif;font-weight:700;text-anchor:middle}
.sg.occupe svg{cursor:default}
.sg .autre{flex:none;display:inline-block;background:none;color:#13878A;font:inherit;font-size:14px;font-weight:700;padding:10px 14px;min-height:44px;text-decoration:underline;text-underline-offset:3px;border:0;cursor:pointer}
.sg .autre[hidden]{display:none}
.sg .dit{min-height:20px;font-size:14px;line-height:1.45;color:#4B6461;margin:2px 0 0}
.sg .dit.non{color:#B4432F;font-weight:700}
</style>
<div class='carte'><h2>Signer le bon de commande</h2>
<div class='info'>Ajoutez la photo ou le scan de votre <b>cachet et signature</b>, sur papier blanc (PNG ou JPEG, 2 Mo au maximum).</div>
<div class='sg' id='sg'>
<input type='file' id='sgFic' accept='image/png,image/jpeg' tabindex='-1' aria-hidden='true'>
<svg id='sgSvg' viewBox='0 0 360 220' role='button' tabindex='0' aria-label='Ajouter ma signature'>
<defs><clipPath id='sgClip'><path id='sgDecoupe'/></clipPath><clipPath id='sgCoins'><rect x='-60' y='-38' width='120' height='76' rx='8'/></clipPath></defs>
<path id='sgForme' fill='#FAF6EF' stroke='#DCD2C1' stroke-width='1.5'/>
<g clip-path='url(#sgClip)'><rect id='sgPlein' y='90' height='130' fill='#13878A' x='360' width='0'/></g>
<g id='sgFeuille' style='display:none'><rect x='-61' y='-39' width='122' height='78' rx='9' fill='#fff' stroke='#DCD2C1' stroke-width='1.5'/>
<image id='sgImg' x='-56' y='-34' width='112' height='68' preserveAspectRatio='xMidYMid meet' clip-path='url(#sgCoins)'/></g>
<g id='sgNuage' fill='none' stroke='#13878A' stroke-width='2.2' stroke-linecap='round' stroke-linejoin='round'>
<path d='M-6 7H-8a5.6 5.6 0 0 1-.6-11.2A8 8 0 0 1 6.8-5.6 6.3 6.3 0 0 1 7.6 7H6'/><path d='M0 10V-1M-4 3l4-4 4 4'/></g>
<path id='sgCoche' d='M-8 .5l5.5 5.5L8-5.5' pathLength='1' fill='none' stroke='#fff' stroke-width='3.2' stroke-linecap='round' stroke-linejoin='round' stroke-dasharray='1' stroke-dashoffset='1' style='display:none'/>
<text id='sgTexte' font-size='16' fill='#16363A' y='165.5'></text>
<text id='sgPct' font-size='17' fill='#13878A' style='display:none'></text>
</svg>
<button type='button' class='autre' id='sgAutre' hidden>Choisir une autre image</button>
<p class='dit' id='sgDit' role='status' aria-live='polite'></p>
</div></div>
<script>(function(){
var $=function(i){return document.getElementById(i)},boite=$('sg'),fic=$('sgFic'),svg=$('sgSvg'),forme=$('sgForme'),dec=$('sgDecoupe'),
plein=$('sgPlein'),feuille=$('sgFeuille'),img=$('sgImg'),nuage=$('sgNuage'),coche=$('sgCoche'),texte=$('sgTexte'),pct=$('sgPct'),autre=$('sgAutre'),dit=$('sgDit');
var CY=160,H=29,calme=matchMedia('(prefers-reduced-motion:reduce)').matches,data=null,etat='vide',survol=false,boucle=0;
function b(v){return v<0?0:v>1?1:v}
function doux(v){v=b(v);return v<.5?4*v*v*v:1-Math.pow(-2*v+2,3)/2}
function sort(v){return 1-Math.pow(1-b(v),4)}
function mix(a,c,k){return a+(c-a)*k}
/* contour de la pilule : bouts ronds + bosse (gauss) autour de la feuille */
function tracer(l,bx,amp){
 var x0=180-l/2,x1=180+l/2,haut=[],bas=[],n=72;
 for(var i=0;i<=n;i++){
  var x=x0+l*(1-Math.cos(Math.PI*i/n))/2,d=Math.min(x-x0,x1-x),r=d<H?Math.sqrt(Math.max(0,H*H-(H-d)*(H-d))):H;
  var e=amp*Math.exp(-Math.pow((x-bx)/34,2))*Math.min(1,Math.sqrt(Math.max(0,d)/H));
  haut.push(x.toFixed(2)+' '+(CY-r-e).toFixed(2));bas.unshift(x.toFixed(2)+' '+(CY+r+e).toFixed(2));}
 var p='M'+haut.join('L')+'L'+bas.join('L')+'Z';forme.setAttribute('d',p);dec.setAttribute('d',p);}
function place(o,x,y,s,r){o.setAttribute('transform','translate('+x.toFixed(2)+' '+y.toFixed(2)+') scale('+s.toFixed(3)+')'+(r?' rotate('+r.toFixed(2)+')':''))}
function voir(o,v){o.style.display=v?'':'none'}
function ecrire(t,x,c){texte.textContent=t;texte.setAttribute('x',x);texte.setAttribute('fill',c||'#16363A');texte.style.opacity=1}
function dire(t,non){dit.textContent=t||'';dit.className='dit'+(non?' non':'')}
function repos(){
 cancelAnimationFrame(boucle);boite.classList.remove('occupe');svg.setAttribute('viewBox',data?'0 0 360 220':'0 112 360 96');
 tracer(284,180,0);plein.setAttribute('width',0);voir(pct,false);voir(coche,false);voir(nuage,true);nuage.style.opacity=1;autre.hidden=!data;
 forme.setAttribute('stroke',survol?'#13878A':'#DCD2C1');forme.setAttribute('stroke-dasharray',survol?'6 5':'none');forme.setAttribute('fill',survol?'#E4F4F0':data?'#13878A':'#FAF6EF');
 nuage.setAttribute('stroke',data&&!survol?'#fff':'#13878A');voir(feuille,!!data);
 if(data)place(feuille,180,66,1.35,-3);
 var t=survol?'Relâchez pour ajouter':data?'Envoyer ma signature':'Ajouter ma signature';
 ecrire(t,193,data&&!survol?'#fff':'#16363A');svg.setAttribute('aria-label',t);place(nuage,88,CY,1.05);etat=data?'pret':'vide';}
function prendre(f){
 if(!f||boite.classList.contains('occupe'))return;
 if(f.type!=='image/png'&&f.type!=='image/jpeg'){dire('Seule une image PNG ou JPEG est acceptée.',1);return}
 if(f.size>2097152){dire('Image trop lourde : 2 Mo au maximum.',1);return}
 var r=new FileReader();r.onerror=function(){dire('Cette image ne peut pas être lue. Choisissez-en une autre.',1)};
 r.onload=function(){var essai=new Image();
  essai.onerror=function(){dire('Cette image ne peut pas être lue. Choisissez-en une autre.',1)};
  essai.onload=function(){data=r.result;img.setAttribute('href',data);dire('Vérifiez l’image, puis envoyez-la.');repos();
   if(!calme){var t0=performance.now();(function va(t){var k=sort((t-t0)/420);if(etat!=='pret')return;place(feuille,180,66,mix(1.1,1.35,k),mix(4,-3,k));if(k<1)requestAnimationFrame(va)})(t0)}};
  essai.src=r.result};
 r.readAsDataURL(f);}
function echec(m){repos();dire(m,1)}
function envoyer(){
 if(!data||etat!=='pret')return;etat='envoi';boite.classList.add('occupe');autre.hidden=true;dire('');
 forme.setAttribute('fill','#FAF6EF');nuage.setAttribute('stroke','#13878A');svg.setAttribute('aria-label','Envoi de la signature');
 var reel=0,rep=null,erreur=null,x=new XMLHttpRequest();
 x.open('POST','@@LIENBON@@');x.setRequestHeader('Content-Type','text/plain');x.timeout=60000;
 x.upload.onprogress=function(e){if(e.lengthComputable)reel=e.loaded/e.total};
 x.onload=function(){if(x.responseText==='OK')rep=1;else erreur=x.status>=500||x.responseText.charAt(0)==='<'?'L’envoi a échoué, réessayez.':x.responseText};
 x.onerror=x.ontimeout=function(){erreur='Connexion impossible, réessayez.'};
 x.send(data);
 var t0=performance.now(),avant=t0,p=0,fin=0,GA=66,DR=294;
 function image(t){
  if(erreur){echec(erreur);return}
  var s=(t-t0)/1000,dt=Math.min(.05,(t-avant)/1000);avant=t;
  if(!fin){
   /* 1. la feuille tombe à gauche et la pilule l'avale */
   var k=doux(s/.62),avale=sort((s-.42)/.4);
   /* 2. elle avance avec le vrai envoi, jamais plus vite que 2,2 s ; les derniers % attendent la réponse */
   var but=s<.7?0:Math.min((s-.7)/2.2,rep?1:reel*.94);p=Math.max(p,Math.min(but,p+dt*1.4));
   var bx=mix(GA,DR,p),vie=Math.sin(s*9)*1.2*(p<1?1:0);
   tracer(284,bx,(15+vie)*avale);
   if(p>0)place(feuille,bx,CY,.44,0);else place(feuille,mix(180,GA,k),mix(66,CY,k*k),mix(1.35,.44,k),mix(-3,-14,Math.sin(k*Math.PI)));
   nuage.style.opacity=1-b(s/.25);texte.style.opacity=1;
   ecrire('Envoi en cours',180,'#4B6461');texte.style.opacity=s<.3?0:Math.min(b((s-.3)/.3),b((Math.abs(bx-180)-84)/22));
   voir(pct,s>.7);pct.textContent=Math.round(p*100)+' %';pct.setAttribute('x',bx);pct.setAttribute('y',CY-H-26);
   if(p>=1&&rep)fin=t;
  }else{
   /* 3. le vert part de la droite, la bosse retombe ; 4. la coche ; 5. la pilule se resserre */
   var f=(t-fin)/1000,v=doux(f/.55),l=mix(284,216,doux((f-.75)/.45));
   tracer(l,DR,15*(1-sort(f/.4)));
   place(feuille,DR,CY,.44*(1-sort(f/.3)),0);voir(feuille,f<.3);
   plein.setAttribute('x',360-330*v);plein.setAttribute('width',330*v);
   pct.style.opacity=1-b((f-.25)/.3);voir(texte,f>.8);
   voir(nuage,false);voir(coche,f>.4);coche.setAttribute('stroke-dashoffset',1-sort((f-.45)/.4));
   place(coche,mix(180,98,doux((f-.75)/.45)),CY,mix(1.25,1,doux((f-.75)/.45)));
   if(f>.8){ecrire('Signature envoyée',194,'#fff');texte.style.opacity=b((f-1.05)/.2)}
   if(f>.55)forme.setAttribute('stroke','#13878A');
   if(f>2.1){location.href=location.pathname+'?bon=1';return}
   if(f>1.2)dit.textContent='Merci, la boutique a reçu votre signature.';
  }
  boucle=requestAnimationFrame(image);}
 if(calme){ /* sans mouvement : seulement le texte et le résultat */
  voir(feuille,false);voir(nuage,false);ecrire('Envoi en cours…',180);
  var at=setInterval(function(){if(erreur){clearInterval(at);echec(erreur)}else if(rep){clearInterval(at);plein.setAttribute('x',0);plein.setAttribute('width',360);ecrire('Signature envoyée',180,'#fff');setTimeout(function(){location.href=location.pathname+'?bon=1'},900)}},80);
 }else boucle=requestAnimationFrame(image);}
function agir(){if(etat==='vide')fic.click();else envoyer()}
svg.onclick=agir;svg.onkeydown=function(e){if(e.key==='Enter'||e.key===' '){e.preventDefault();agir()}};
autre.onclick=function(){fic.click()};fic.onchange=function(){prendre(fic.files[0]);fic.value=''};
['dragenter','dragover'].forEach(function(n){boite.addEventListener(n,function(e){e.preventDefault();if(etat!=='envoi'&&!survol){survol=true;repos()}})});
boite.addEventListener('dragleave',function(e){if(!boite.contains(e.relatedTarget)&&survol){survol=false;repos()}});
boite.addEventListener('drop',function(e){e.preventDefault();if(etat==='envoi')return;survol=false;repos();prendre(e.dataTransfer.files[0])});
repos();})();</script>
)HTML";

QString PagePaiement::signature(const QString &lien)
{
    return QString::fromUtf8(PAGE_SIGNATURE).replace("@@LIENBON@@", lien);
}
