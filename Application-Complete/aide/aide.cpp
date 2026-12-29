// =============================================================================
//  Module Aide : « Darsan3aa chat bot » (partie MÉTIER) — voir aide.h
// =============================================================================
#include "aide.h"

#include <QCryptographicHash>
#include <QHash>
#include <QStringList>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <algorithm>
#include <cmath>

namespace {

QSettings memoire() { return QSettings("DarElSanaa", "Chatbot"); }
QSettings reglagesIa() { return QSettings("DarElSanaa", "Essayage"); }   // même jeton que l'essayage

// Modèles gratuits essayés dans l'ordre (Hugging Face Inference Providers, format OpenAI).
// Modifiable sans recompiler : QSettings DarElSanaa/Chatbot, clé « modeles » (séparés par des virgules).
const QStringList kModelesParDefaut = {"Qwen/Qwen2.5-7B-Instruct", "meta-llama/Llama-3.1-8B-Instruct",
                                       "google/gemma-2-9b-it"};
const int kJetonsMax = 220;   // réponse courte = peu de crédit consommé

QString suffixe(int langue) { return langue == 1 ? "_ar" : langue == 2 ? "_en" : "_fr"; }

QString cleQuestion(const QString &q)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(Aide::normaliser(q).toUtf8(), QCryptographicHash::Md5).toHex().left(16));
}

// Mots vides : ne comptent pas dans la recherche
const QSet<QString> &motsVides()
{
    static const QSet<QString> s = [] {
        QSet<QString> r;
        const QString liste =
            "le la les l un une des de du d a au aux et ou en dans sur pour par avec sans ce cet cette ces "
            "je j tu il elle on nous vous ils elles me m te t se s mon ma mes ton ta tes son sa ses notre votre "
            "leur leurs est sont etre ai as avons avez ont fait faire peut peux puis pouvez veux voudrais "
            "comment quoi que qu qui quel quelle quels quelles ou quand pourquoi est-ce ce c y ne pas plus "
            "svp stp merci bien tres aussi alors donc mais si oui non app application logiciel darsan3a darsan3aa "
            "how to the a an do i can is what where my in of you your are does for with and it this "
            "في من على الى ان او و ما ماذا كيف هل هو هي انا انت عن مع هذا هذه ذلك تلك كل لي لك "
            "اريد يمكن يمكنني ممكن التطبيق برنامج";
        for (const QString &m : liste.split(' ', Qt::SkipEmptyParts)) r.insert(Aide::normaliser(m));
        return r;
    }();
    return s;
}

// Deux mots « se ressemblent » : égaux, ou l'un commence par l'autre (4 lettres au moins)
// ex. « ajouter » ~ « ajout », « commandes » ~ « commande », « منتجات » ~ « منتج »
double ressemblance(const QString &a, const QString &b)
{
    if (a == b) return 1.0;
    const QString &court = a.size() <= b.size() ? a : b;
    const QString &longg = a.size() <= b.size() ? b : a;
    if (court.size() >= 4 && longg.startsWith(court)) return 0.8;
    if (court.size() >= 5 && longg.startsWith(court.left(court.size() - 1))) return 0.6;
    return 0;
}

} // namespace

// =============================================================================
// BASE DE CONNAISSANCES DE L'APPLICATION
// =============================================================================
const QVector<SujetAide> &Aide::sujets()
{
    static const QVector<SujetAide> base = [] {
    QVector<SujetAide> b = {
        // ---------------- général ----------------
        {"salut", "general", "Bonjour", "مرحبا",
         "bonjour salut hello hey coucou bonsoir cava aslema", "مرحبا سلام اهلا صباح مساء",
         "Bonjour ! Je suis <b>Darsan3aa chat bot</b>. Posez-moi une question sur l'application "
         "(articles, commandes, clients, stock...) ou choisissez une question ci-dessous.",
         "مرحبا! أنا <b>Darsan3aa chat bot</b>. اطرح عليّ سؤالا عن التطبيق (المنتجات، الطلبيات، الحرفاء، المخزون...) "
         "أو اختر سؤالا من الأسفل."},
        {"merci", "general", "Merci", "شكرا",
         "merci thanks parfait super top genial", "شكرا مشكور ممتاز رائع",
         "Avec plaisir ! N'hésitez pas si vous avez une autre question.",
         "بكل سرور! لا تتردد إذا كان لديك سؤال آخر."},
        {"bot", "general", "Qui es-tu ?", "من أنت؟",
         "qui chatbot bot robot assistant aide", "من انت روبوت مساعد مساعدة",
         "Je suis l'assistant de <b>Dar el San3aa</b>. Je connais tous les modules de l'application et je lis "
         "les chiffres en direct dans la base. J'apprends grâce à vos notes : une mauvaise note me fait changer "
         "de réponse la fois suivante.",
         "أنا مساعد <b>دار الصنعة</b>. أعرف كل وحدات التطبيق وأقرأ الأرقام مباشرة من قاعدة البيانات. "
         "أتعلم من تقييماتك: التقييم السيئ يجعلني أغيّر إجابتي في المرة القادمة."},
        {"chiffres", "accueil", "Quels sont les chiffres du moment ?", "ما هي الأرقام الحالية؟",
         "combien nombre chiffres total statistiques resume bilan situation tableau bord",
         "كم عدد ارقام احصائيات ملخص مجموع",
         "En ce moment dans la base :<br>• <b>{produits}</b> articles (dont <b>{rupture}</b> en rupture)<br>"
         "• <b>{commandes}</b> commandes, dont <b>{preparation}</b> en préparation<br>• <b>{clients}</b> clients, "
         "<b>{fournisseurs}</b> fournisseurs<br>• <b>{employes}</b> employés, <b>{machines}</b> équipements",
         "حاليا في قاعدة البيانات:<br>• <b>{produits}</b> منتج (منها <b>{rupture}</b> نفد مخزونها)<br>"
         "• <b>{commandes}</b> طلبية، منها <b>{preparation}</b> قيد التحضير<br>• <b>{clients}</b> حريف، "
         "<b>{fournisseurs}</b> مزوّد<br>• <b>{employes}</b> موظف، <b>{machines}</b> معدّة"},
        {"langue", "general", "Comment changer la langue ?", "كيف أغيّر اللغة؟",
         "langue arabe francais changer traduire traduction", "لغة اللغة عربية فرنسية تغيير ترجمة",
         "Cliquez sur votre <b>profil</b> en haut à droite : la fenêtre « Mon profil » s'ouvre. Dans "
         "<b>Langue</b>, choisissez français ou arabe et confirmez. Toute l'application change, et je vous "
         "réponds aussi dans cette langue.",
         "اضغط على <b>ملفك الشخصي</b> في أعلى اليمين: تفتح نافذة « ملفي ». في <b>اللغة</b> اختر الفرنسية أو "
         "العربية ثم أكّد. يتغيّر كل التطبيق، وأجيبك أنا أيضا بهذه اللغة."},
        {"sombre", "general", "Comment passer en mode sombre ?", "كيف أفعّل الوضع الداكن؟",
         "sombre clair theme apparence nuit noir couleur fond", "داكن فاتح مظهر ليلي اسود",
         "Cliquez sur votre <b>profil</b> en haut à droite, puis dans <b>Apparence</b> choisissez "
         "<b>Mode clair</b> ou <b>Mode sombre</b>. Le choix est gardé pour votre compte.",
         "اضغط على <b>ملفك الشخصي</b> في أعلى اليمين، ثم في <b>المظهر</b> اختر <b>الوضع الفاتح</b> أو "
         "<b>الوضع الداكن</b>. يُحفظ الاختيار لحسابك."},
        {"sons", "general", "Comment couper les sons ?", "كيف أوقف الأصوات؟",
         "son sons couper muet bruit volume audio", "صوت اصوات كتم ايقاف",
         "Cliquez sur votre <b>profil</b> en haut à droite, puis dans <b>Sons</b> choisissez « coupés ». "
         "Les effets sonores (intro, notifications, commandes) ne seront plus joués.",
         "اضغط على <b>ملفك الشخصي</b> في أعلى اليمين، ثم في <b>الأصوات</b> اختر « مغلقة ». "
         "لن تُشغَّل المؤثرات الصوتية بعد ذلك."},
        {"faceid", "general", "Comment se connecter avec le visage ?", "كيف أدخل بالوجه؟",
         "visage face id webcam camera reconnaissance connexion enregistrer", "وجه بصمة كاميرا دخول تسجيل",
         "Sur la page de connexion : <b>Enregistrer mon visage</b> (login + mot de passe, puis la webcam) une "
         "seule fois. Ensuite, <b>Se connecter avec le visage</b>. Un administrateur peut supprimer un Face ID "
         "avec <b>Gérer les Face ID</b>.",
         "في صفحة الدخول: <b>تسجيل وجهي</b> (المعرّف وكلمة السر ثم الكاميرا) مرة واحدة. بعدها "
         "<b>الدخول بالوجه</b>. يمكن للمسؤول حذف بصمة وجه من <b>إدارة بصمات الوجه</b>."},
        {"motdepasse", "general", "J'ai oublié mon mot de passe", "نسيت كلمة السر",
         "mot passe oublie password perdu reinitialiser", "كلمة السر نسيت سر مرور",
         "Sur la page de connexion, cliquez sur <b>Mot de passe oublié ?</b> et suivez les étapes. "
         "Si vous avez enregistré votre visage, vous pouvez aussi vous connecter avec le Face ID.",
         "في صفحة الدخول اضغط على <b>نسيت كلمة السر؟</b> واتبع الخطوات. "
         "إذا سجّلت وجهك يمكنك أيضا الدخول بالوجه."},
        {"deconnexion", "general", "Comment se déconnecter ?", "كيف أسجّل الخروج؟",
         "deconnexion deconnecter quitter sortir session fermer", "خروج تسجيل الخروج مغادرة",
         "Bouton <b>Déconnexion</b> en haut à droite, puis « Se déconnecter » pour confirmer. "
         "Vous revenez à la page de connexion.",
         "زر <b>تسجيل الخروج</b> في أعلى اليمين، ثم « تسجيل الخروج » للتأكيد. تعود إلى صفحة الدخول."},
        {"notifications", "general", "À quoi sert la cloche ?", "ما فائدة الجرس؟",
         "cloche notification notifications alerte alertes badge", "جرس اشعار اشعارات تنبيه",
         "La <b>cloche</b> en haut montre les alertes de toute l'application (devis confirmé, stock insuffisant, "
         "achat reçu, commande prête...). Le chiffre rouge = nouvelles alertes. Un clic sur une alerte ouvre "
         "le bon module.",
         "<b>الجرس</b> في الأعلى يعرض تنبيهات كل التطبيق (عرض سعر مؤكّد، مخزون غير كاف، شراء مستلم، طلبية جاهزة...). "
         "الرقم الأحمر = تنبيهات جديدة. الضغط على تنبيه يفتح الوحدة المعنية."},
        {"recherche", "general", "Comment rechercher ?", "كيف أبحث؟",
         "rechercher recherche chercher trouver filtre filtrer", "بحث ابحث ايجاد تصفية",
         "Utilisez la <b>barre de recherche</b> en haut : elle filtre la page affichée (articles, commandes, "
         "clients...). Les <b>pastilles</b> sous le titre filtrent par saison, statut, etc.",
         "استعمل <b>شريط البحث</b> في الأعلى: يصفّي الصفحة المعروضة (منتجات، طلبيات، حرفاء...). "
         "<b>الأزرار الصغيرة</b> تحت العنوان تصفّي حسب الموسم أو الحالة..."},
        {"cleapi", "general", "Faut-il une clé API pour les IA ?", "هل يلزم مفتاح API للذكاء الاصطناعي؟",
         "cle api jeton token hugging face ia intelligence artificielle gratuit payant reglages",
         "مفتاح api رمز ذكاء اصطناعي مجاني",
         "Une seule clé suffit : le <b>jeton Hugging Face gratuit</b> (« Réglages IA » de l'essayage, ou "
         "l'icône de réglage de ce chat). Il sert à l'essayage virtuel et à mes réponses avancées. "
         "La saison, la recoloration et les mesures sont calculées dans l'application, sans clé.",
         "مفتاح واحد يكفي: <b>رمز Hugging Face المجاني</b> (« إعدادات الذكاء الاصطناعي » في القياس الافتراضي "
         "أو أيقونة الإعدادات في هذه المحادثة). يُستعمل للقياس الافتراضي ولإجاباتي المتقدمة. "
         "الموسم وإعادة التلوين والمقاسات تُحسب داخل التطبيق بدون مفتاح."},
        // ---------------- produits ----------------
        {"ajouterproduit", "produits", "Comment ajouter un article ?", "كيف أضيف منتجا؟",
         "ajouter article produit nouveau creer vetement enregistrer robe kaftan",
         "اضافة اضيف منتج منتجا مقال جديد ملابس",
         "1. Menu <b>Produits</b>.<br>2. <b>+ Ajouter un article</b> en haut à droite.<br>3. Remplissez nom, "
         "catégorie, tissu, coupe, prix, photo et couleurs.<br>4. L'IA propose la <b>saison</b> toute seule.<br>"
         "5. <b>Enregistrer</b>.",
         "1. قائمة <b>المنتجات</b>.<br>2. <b>+ إضافة منتج</b> في أعلى اليمين.<br>3. املأ الاسم والصنف والقماش "
         "والقصّة والسعر والصورة والألوان.<br>4. يقترح الذكاء الاصطناعي <b>الموسم</b> وحده.<br>5. <b>حفظ</b>."},
        {"saison", "produits", "Comment l'IA trouve la saison ?", "كيف يحدد الذكاء الاصطناعي الموسم؟",
         "saison ia classer classement tissu coupe hiver ete printemps automne trier",
         "موسم فصل شتاء صيف ربيع خريف قماش تصنيف",
         "En ajoutant un article, l'IA regarde le <b>type de tissu</b>, la <b>coupe</b> et la catégorie, et les "
         "compare aux articles déjà classés. Elle affiche le pourcentage de chaque saison et choisit la plus "
         "probable. Vous pouvez la changer ; les pastilles <b>Printemps / Été / Automne / Hiver</b> trient la page.",
         "عند إضافة منتج، ينظر الذكاء الاصطناعي إلى <b>نوع القماش</b> و<b>القصّة</b> والصنف ويقارنها "
         "بالمنتجات المصنّفة. يعرض نسبة كل موسم ويختار الأرجح. يمكنك تغييره؛ وأزرار "
         "<b>الربيع / الصيف / الخريف / الشتاء</b> ترتّب الصفحة."},
        {"couleur", "produits", "Comment saisir une couleur en code hex ?", "كيف أدخل لونا برمز hex؟",
         "couleur couleurs hex hexadecimal code teinte rgb", "لون الوان رمز hex",
         "Dans le formulaire de l'article, carte <b>couleurs</b> : tapez le code (ex. <b>#E2712B</b>) et la "
         "couleur s'affiche tout de suite. Chaque couleur a son stock, ses tailles et son prix ; l'IA recolore "
         "la photo pour les autres couleurs.",
         "في استمارة المنتج، بطاقة <b>الألوان</b>: اكتب الرمز (مثلا <b>#E2712B</b>) فيظهر اللون مباشرة. "
         "لكل لون مخزونه ومقاساته وسعره؛ ويعيد الذكاء الاصطناعي تلوين الصورة للألوان الأخرى."},
        {"photo", "produits", "Comment ajouter la photo d'un article ?", "كيف أضيف صورة منتج؟",
         "photo image insérer inserer telecharger importer picture", "صورة صور ادراج تحميل",
         "Dans <b>Nouvel article</b> ou <b>Modifier</b>, cliquez sur la zone de la photo et choisissez une "
         "image (JPG, PNG). Elle s'affiche sur la carte de l'article et dans le catalogue.",
         "في <b>منتج جديد</b> أو <b>تعديل</b>، اضغط على منطقة الصورة واختر صورة (JPG أو PNG). "
         "تظهر على بطاقة المنتج وفي الكتالوج."},
        {"essayage", "produits", "Comment utiliser l'essayage virtuel ?", "كيف أستعمل القياس الافتراضي؟",
         "essayage virtuel essayer mannequin tenue porter try", "قياس افتراضي تجربة عارض",
         "Page <b>Produits</b> → bouton <b>Essayage</b>. Choisissez le genre et la taille, puis les articles "
         "de la collection : l'IA gratuite habille le mannequin. Sans jeton, environ 3 photos par jour ; avec "
         "le jeton Hugging Face gratuit (<b>Réglages IA</b>), beaucoup plus.",
         "صفحة <b>المنتجات</b> ← زر <b>القياس</b>. اختر الجنس والمقاس ثم منتجات المجموعة: يُلبس الذكاء "
         "الاصطناعي المجاني العارض. بدون رمز حوالي 3 صور يوميا؛ ومع رمز Hugging Face المجاني "
         "(<b>إعدادات الذكاء الاصطناعي</b>) أكثر بكثير."},
        {"catalogue", "produits", "Comment imprimer le catalogue ?", "كيف أطبع الكتالوج؟",
         "imprimer impression catalogue pdf exporter", "طباعة اطبع كتالوج pdf",
         "Page <b>Produits</b> → <b>Imprimer</b> : aperçu du catalogue puis PDF, PNG ou imprimante.",
         "صفحة <b>المنتجات</b> ← <b>طباعة</b>: معاينة الكتالوج ثم PDF أو PNG أو الطابعة."},
        {"devis", "produits", "Comment faire un devis ?", "كيف أعدّ عرض سعر؟",
         "devis proforma offre prix remise client", "عرض سعر تسعيرة خصم",
         "Page <b>Produits</b> → <b>Devis</b> → <b>+ Nouveau devis</b> (ou « Faire un devis » dans la fiche d'un "
         "article). Choisissez le client, les articles et couleurs, la remise, puis <b>Imprimer / envoyer</b>. "
         "Quand le client confirme, le devis devient une commande.",
         "صفحة <b>المنتجات</b> ← <b>عروض الأسعار</b> ← <b>+ عرض سعر جديد</b> (أو « إعداد عرض سعر » من بطاقة "
         "المنتج). اختر الحريف والمنتجات والألوان والخصم ثم <b>طباعة / إرسال</b>. عندما يؤكّد الحريف يصبح "
         "العرض طلبية."},
        // ---------------- commandes ----------------
        {"ajoutercommande", "commandes", "Comment passer une commande ?", "كيف أضيف طلبية؟",
         "commande commandes nouvelle ajouter passer creer dicter micro", "طلبية طلب جديدة اضافة",
         "Menu <b>Commandes</b> → <b>Nouvelle commande</b>. Choisissez le client, ajoutez les produits "
         "(<b>+ Ajouter un produit</b>) puis <b>Enregistrer la commande</b>. Astuce : le bouton <b>Dicter</b> "
         "remplit la commande à la voix.",
         "قائمة <b>الطلبيات</b> ← <b>طلبية جديدة</b>. اختر الحريف وأضف المنتجات (<b>+ إضافة منتج</b>) ثم "
         "<b>حفظ الطلبية</b>. نصيحة: زر <b>إملاء</b> يملأ الطلبية بالصوت."},
        {"statut", "commandes", "Comment suivre une commande ?", "كيف أتابع طلبية؟",
         "suivre suivi statut livraison livrer expedier etat preparation livree signature",
         "متابعة حالة توصيل تسليم شحن",
         "Chaque commande passe par <b>Préparation</b> → <b>En cours</b> (expédiée) → <b>Livrée</b>. "
         "Le client signe la réception sur son téléphone (lien de suivi) ou sur le PC avec « Faire signer ». "
         "L'onglet <b>Ventes</b> montre toutes les étapes.",
         "تمر كل طلبية بـ <b>التحضير</b> ← <b>قيد التنفيذ</b> (مشحونة) ← <b>مسلّمة</b>. يوقّع الحريف الاستلام "
         "على هاتفه (رابط المتابعة) أو على الحاسوب بـ « توقيع ». يعرض تبويب <b>المبيعات</b> كل المراحل."},
        {"facture", "commandes", "Où trouver la facture ?", "أين أجد الفاتورة؟",
         "facture factures bon livraison commande document pdf", "فاتورة فواتير وصل تسليم",
         "Page <b>Commandes</b> → onglet <b>Ventes</b> : cliquez sur l'étape <b>Facture</b> (elle est faite "
         "quand le client a signé la réception). Bon de commande et bon de livraison sont aux étapes d'avant. "
         "Les ventes terminées sont dans <b>Historique</b>.",
         "صفحة <b>الطلبيات</b> ← تبويب <b>المبيعات</b>: اضغط على مرحلة <b>الفاتورة</b> (تُنجز عند توقيع "
         "الحريف). وصل الطلب ووصل التسليم في المراحل السابقة. المبيعات المنتهية في <b>السجل</b>."},
        {"excel", "commandes", "Comment exporter en Excel ou PDF ?", "كيف أصدّر إلى Excel أو PDF؟",
         "excel exporter export rapport xlsx pdf tableau", "تصدير اكسل تقرير",
         "Page <b>Commandes</b> → <b>Exporter</b> (Excel .xlsx ou PDF). Les modules Employés et Clients ont "
         "aussi leur bouton <b>Exporter</b> en haut à droite.",
         "صفحة <b>الطلبيات</b> ← <b>تصدير</b> (Excel أو PDF). لوحدتي الموظفين والحرفاء أيضا زر "
         "<b>تصدير</b> في أعلى اليمين."},
        // ---------------- clients ----------------
        {"ajouterclient", "clients", "Comment ajouter un client ?", "كيف أضيف حريفا؟",
         "client clients ajouter nouveau fidelite acheteur", "حريف زبون عميل اضافة جديد",
         "Menu <b>Clients</b> → <b>+ Nouveau client</b>, remplissez la fiche puis <b>Enregistrer le client</b>. "
         "La fiche montre ses commandes et sa fidélité.",
         "قائمة <b>الحرفاء</b> ← <b>+ حريف جديد</b>، املأ البطاقة ثم <b>حفظ الحريف</b>. تعرض البطاقة "
         "طلبياته ووفاءه."},
        // ---------------- fournisseurs ----------------
        {"ajouterfournisseur", "fournisseurs", "Comment ajouter un fournisseur ?", "كيف أضيف مزوّدا؟",
         "fournisseur fournisseurs ajouter nouveau gps carte localisation adresse", "مزود مورد اضافة خريطة موقع",
         "Menu <b>Fournisseurs</b> → <b>Ajouter un fournisseur</b> : société, e-mail, numéros, adresse. "
         "Placez-le sur la <b>carte</b> (ou collez le lien Google Maps), puis Enregistrer.",
         "قائمة <b>المزوّدين</b> ← <b>إضافة مزوّد</b>: الشركة والبريد والأرقام والعنوان. ضعه على "
         "<b>الخريطة</b> (أو الصق رابط Google Maps) ثم احفظ."},
        {"achat", "fournisseurs", "Comment commander chez un fournisseur ?", "كيف أشتري من مزوّد؟",
         "achat achats acheter demande reception bon matiere tissu commander fournisseur",
         "شراء مشتريات طلب شراء استلام قماش",
         "Page <b>Fournisseurs</b> → onglet <b>Achats</b> : <b>Demande d'achat</b> (envoyée par e-mail) → "
         "<b>Bon de commande</b> quand il accepte → <b>Réceptionner</b> : les quantités entrent dans le stock → "
         "<b>Facture d'achat</b>.",
         "صفحة <b>المزوّدين</b> ← تبويب <b>المشتريات</b>: <b>طلب شراء</b> (يُرسل بالبريد) ← <b>وصل طلب</b> "
         "عند القبول ← <b>استلام</b>: تدخل الكميات إلى المخزون ← <b>فاتورة شراء</b>."},
        // ---------------- employés ----------------
        {"ajouteremploye", "employes", "Comment ajouter un employé ?", "كيف أضيف موظفا؟",
         "employe employes ajouter nouveau personnel salarie ouvrier", "موظف عامل اضافة جديد",
         "Menu <b>Employés</b> → <b>+ Ajouter un employé</b>, remplissez la fiche (photo comprise) puis "
         "<b>Enregistrer l'employé</b>.",
         "قائمة <b>الموظفين</b> ← <b>+ إضافة موظف</b>، املأ البطاقة (مع الصورة) ثم <b>حفظ الموظف</b>."},
        {"presences", "employes", "Comment gérer les plannings ?", "كيف أدير جداول العمل؟",
         "presence presences pointage absence emploi temps planning horaire statistiques",
         "حضور غياب جدول توقيت احصائيات",
         "Page <b>Employés</b> → <b>Planning</b> (bouton « Générer le planning ») ; "
         "<b>Statistiques</b> montre la répartition et les présences.",
         "صفحة <b>الموظفين</b> ← <b>جداول العمل</b> (زر « إنشاء جدول العمل »)؛ "
         "<b>الإحصائيات</b> تعرض التوزيع والحضور."},
        // ---------------- équipements ----------------
        {"equipement", "equipements", "Comment gérer les machines ?", "كيف أدير الآلات؟",
         "equipement equipements machine machines panne maintenance planning pieces cadenas reparation",
         "معدات الة الات عطب صيانة قطع",
         "Menu <b>Équipements</b> → <b>+ Nouvel équipement</b>. Boutons <b>Planning</b> (maintenances), "
         "<b>Pièces</b> (pièces de rechange) et <b>Cadenas</b> (machines bloquées pour sécurité).",
         "قائمة <b>المعدات</b> ← <b>+ معدّة جديدة</b>. أزرار <b>التخطيط</b> (الصيانة) و<b>القطع</b> "
         "(قطع الغيار) و<b>الأقفال</b> (الآلات المقفلة للسلامة)."},
    };
    // anglais : question | mots-clés | réponse
    static const QHash<QString, QStringList> en = {
        {"salut", {"Hello", "hello hi hey good morning evening",
                   "Hello! I am <b>Darsan3aa chat bot</b>. Ask me a question about the application "
                   "(items, orders, clients, stock...) or choose a question below."}},
        {"merci", {"Thank you", "thanks thank you great perfect", "You're welcome! Feel free to ask another question."}},
        {"bot", {"Who are you?", "who chatbot bot robot assistant help",
                 "I am the <b>Dar el San3aa</b> assistant. I know every module of the application and I read the "
                 "live figures in the database. I learn from your ratings: a bad rating makes me change my answer next time."}},
        {"chiffres", {"What are the current figures?", "how many number figures total statistics summary dashboard",
                      "Right now in the database:<br>• <b>{produits}</b> items (<b>{rupture}</b> out of stock)<br>"
                      "• <b>{commandes}</b> orders, <b>{preparation}</b> in preparation<br>• <b>{clients}</b> clients, "
                      "<b>{fournisseurs}</b> suppliers<br>• <b>{employes}</b> employees, <b>{machines}</b> machines"}},
        {"langue", {"How do I change the language?", "language arabic french english change translate",
                    "Click your <b>profile</b> at the top right: the « My profile » window opens. In <b>Language</b>, "
                    "choose French, English or Arabic. The whole application changes, and I answer in that language too."}},
        {"sombre", {"How do I switch to dark mode?", "dark light theme appearance night mode",
                    "Click your <b>profile</b> at the top right, then in <b>Appearance</b> choose <b>Light</b> or "
                    "<b>Dark</b>. The choice is kept for your account."}},
        {"sons", {"How do I turn off the sounds?", "sound sounds mute volume audio off",
                  "Click your <b>profile</b> at the top right, then in <b>Sounds</b> choose « Off ». Sound effects "
                  "(intro, notifications, orders) will no longer play."}},
        {"faceid", {"How do I sign in with my face?", "face id webcam camera recognition sign login register",
                    "On the sign-in page: <b>Register my face</b> (login + password, then the webcam) once. Then "
                    "<b>Sign in with my face</b>. An administrator can delete a Face ID with <b>Manage Face IDs</b>."}},
        {"motdepasse", {"I forgot my password", "password forgot forgotten lost reset",
                        "On the sign-in page, click <b>Forgot your password?</b> and follow the steps. If you registered "
                        "your face, you can also sign in with Face ID."}},
        {"deconnexion", {"How do I log out?", "log out logout sign quit exit session",
                         "<b>Log out</b> button at the top right, then « Log out » to confirm. You go back to the sign-in page."}},
        {"notifications", {"What is the bell for?", "bell notification notifications alert alerts badge",
                           "The <b>bell</b> at the top shows the alerts of the whole application (quote confirmed, not "
                           "enough stock, purchase received, order ready...). The red number = new alerts. Clicking an "
                           "alert opens the right module."}},
        {"recherche", {"How do I search?", "search find filter look",
                       "Use the <b>search bar</b> at the top: it filters the page shown (items, orders, clients...). "
                       "The <b>badges</b> under the title filter by season, status, etc."}},
        {"cleapi", {"Do the AIs need an API key?", "api key token hugging face ai artificial intelligence free paid settings",
                    "One key is enough: the <b>free Hugging Face token</b> (« AI settings » of the try-on, or the key "
                    "icon of this chat). It is used for the virtual try-on and my advanced answers. Season, recolouring "
                    "and measurements are calculated in the application, with no key."}},
        {"ajouterproduit", {"How do I add an item?", "add item product new create garment save dress kaftan",
                            "1. <b>Products</b> menu.<br>2. <b>+ Add an item</b> at the top right.<br>3. Fill in name, "
                            "category, fabric, cut, price, photo and colours.<br>4. The AI suggests the <b>season</b> by "
                            "itself.<br>5. <b>Save</b>."}},
        {"saison", {"How does the AI find the season?", "season ai classify sort fabric cut winter summer spring autumn",
                    "When you add an item, the AI looks at the <b>fabric type</b>, the <b>cut</b> and the category, and "
                    "compares them with the items already classified. It shows the percentage of each season and picks "
                    "the most likely one. You can change it; the <b>Spring / Summer / Autumn / Winter</b> badges sort the page."}},
        {"couleur", {"How do I enter a colour with a hex code?", "colour color colours hex hexadecimal code shade rgb",
                     "In the item form, <b>colours</b> card: type the code (e.g. <b>#E2712B</b>) and the colour shows "
                     "straight away. Each colour has its own stock, sizes and price; the AI recolours the photo for the other colours."}},
        {"photo", {"How do I add an item photo?", "photo image picture insert upload import",
                   "In <b>New item</b> or <b>Edit</b>, click the photo area and choose an image (JPG, PNG). It shows on "
                   "the item card and in the catalogue."}},
        {"essayage", {"How do I use the virtual try-on?", "try on virtual fitting mannequin model outfit wear",
                      "<b>Products</b> page → <b>Try-on</b> button. Choose the gender and size, then items from the "
                      "collection: the free AI dresses the model. Without a token, about 3 photos a day; with the free "
                      "Hugging Face token (<b>AI settings</b>), many more."}},
        {"catalogue", {"How do I print the catalogue?", "print printing catalogue catalog pdf export",
                       "<b>Products</b> page → <b>Print</b>: catalogue preview, then PDF, PNG or printer."}},
        {"devis", {"How do I make a quote?", "quote quotation proforma offer price discount client",
                   "<b>Products</b> page → <b>Quotes</b> → <b>+ New quote</b> (or « Make a quote » on an item). Choose "
                   "the client, the items and colours, the discount, then <b>Print / send</b>. When the client confirms, "
                   "the quote becomes an order."}},
        {"ajoutercommande", {"How do I place an order?", "order orders new add place create dictate microphone",
                             "<b>Orders</b> menu → <b>New order</b>. Choose the client, add the products (<b>+ Add a "
                             "product</b>) then <b>Save the order</b>. Tip: the <b>Dictate</b> button fills the order by voice."}},
        {"statut", {"How do I track an order?", "track tracking status delivery deliver ship state preparation delivered signature",
                    "Each order goes through <b>Preparation</b> → <b>In progress</b> (shipped) → <b>Delivered</b>. The "
                    "client signs the reception on their phone (tracking link) or on the PC with « Get it signed ». "
                    "The <b>Sales</b> tab shows every step."}},
        {"facture", {"Where do I find the invoice?", "invoice invoices bill delivery note document pdf",
                     "<b>Orders</b> page → <b>Sales</b> tab: click the <b>Invoice</b> step (it is made when the client has "
                     "signed the reception). The purchase order and delivery note are the steps before. Completed sales "
                     "are in <b>History</b>."}},
        {"excel", {"How do I export to Excel or PDF?", "excel export report xlsx pdf table",
                   "<b>Orders</b> page → <b>Export</b> (Excel .xlsx or PDF). The Employees and Clients modules also "
                   "have an <b>Export</b> button at the top right."}},
        {"ajouterclient", {"How do I add a client?", "client clients customer add new loyalty buyer",
                           "<b>Clients</b> menu → <b>+ New client</b>, fill in the record then <b>Save the client</b>. "
                           "The record shows their orders and loyalty."}},
        {"ajouterfournisseur", {"How do I add a supplier?", "supplier suppliers add new gps map location address",
                                "<b>Suppliers</b> menu → <b>Add a supplier</b>: company, e-mail, numbers, address. Place "
                                "it on the <b>map</b> (or paste the Google Maps link), then save."}},
        {"achat", {"How do I order from a supplier?", "purchase purchases buy request reception receive material fabric supplier",
                   "<b>Suppliers</b> page → <b>Purchases</b> tab: <b>Purchase request</b> (sent by e-mail) → <b>Purchase "
                   "order</b> when they accept → <b>Receive</b>: the quantities go into stock → <b>Purchase invoice</b>."}},
        {"ajouteremploye", {"How do I add an employee?", "employee employees staff add new worker",
                            "<b>Employees</b> menu → <b>+ Add an employee</b>, fill in the record (photo included) then "
                            "<b>Save the employee</b>."}},
        {"presences", {"How do I manage work schedules?", "attendance absence schedule timetable hours statistics presence",
                       "<b>Employees</b> page → <b>Work schedules</b> (« Generate the schedule » button); "
                       "<b>Statistics</b> shows the distribution and attendance."}},
        {"equipement", {"How do I manage the machines?", "equipment machine machines breakdown broken maintenance schedule parts lock repair",
                        "<b>Equipment</b> menu → <b>+ New equipment</b>. <b>Schedule</b> (maintenance), <b>Parts</b> "
                        "(spare parts) and <b>Locks</b> (machines locked for safety) buttons."}},
    };
    for (SujetAide &s : b) {
        const QStringList e = en.value(s.id);
        if (e.size() == 3) { s.questionEn = e[0]; s.motsEn = e[1]; s.reponseEn = e[2]; }
    }
    return b;
    }();
    return base;
}

const SujetAide *Aide::sujet(const QString &id)
{
    for (const SujetAide &s : sujets())
        if (s.id == id) return &s;
    return nullptr;
}

QStringList Aide::questionsPreparees(const QString &module, int nombre)
{
    QStringList r;
    for (const SujetAide &s : sujets())
        if (s.module == module && r.size() < nombre - 1) r << s.id;
    // des questions générales utiles pour compléter
    for (const char *id : {"chiffres", "ajouterproduit", "ajoutercommande", "langue", "cleapi"})
        if (r.size() < nombre && !r.contains(QLatin1String(id))) r << QString::fromLatin1(id);
    return r;
}

Aide::Aide(QObject *parent) : QObject(parent) {}

// =============================================================================
// TEXTE : normalisation et mots
// =============================================================================
QString Aide::normaliser(const QString &texte)
{
    const QString d = texte.toLower().normalized(QString::NormalizationForm_D);
    QString r;
    r.reserve(d.size());
    for (QChar c : d) {
        const ushort u = c.unicode();
        if (c.category() == QChar::Mark_NonSpacing) continue;   // accents latins, voyelles arabes
        if (u == 0x0640) continue;                              // tatweel
        if (u == 0x0623 || u == 0x0625 || u == 0x0622 || u == 0x0671) c = QChar(0x0627);   // أ إ آ -> ا
        else if (u == 0x0629) c = QChar(0x0647);                // ة -> ه
        else if (u == 0x0649) c = QChar(0x064A);                // ى -> ي
        else if (u == 0x0624) c = QChar(0x0648);                // ؤ -> و
        else if (u == 0x0626) c = QChar(0x064A);                // ئ -> ي
        r += c;
    }
    return r;
}

QStringList Aide::mots(const QString &texte)
{
    static const QRegularExpression separateurs("[^\\p{L}\\p{N}]+");
    QStringList r;
    for (QString m : normaliser(texte).split(separateurs, Qt::SkipEmptyParts)) {
        // article arabe « ال » et préfixes « و / ب / ل » collés (mots assez longs seulement)
        if (m.size() > 4 && m.startsWith(QString::fromUtf8("ال"))) m = m.mid(2);
        else if (m.size() > 5 && (m.startsWith(QString::fromUtf8("وال")) || m.startsWith(QString::fromUtf8("بال"))
                                  || m.startsWith(QString::fromUtf8("لل"))))
            m = m.mid(m.startsWith(QString::fromUtf8("لل")) ? 2 : 3);
        if (m.size() > 4 && (m.endsWith('s') || m.endsWith('x'))) m.chop(1);   // pluriels français
        if (m.size() < 2 || motsVides().contains(m)) continue;
        if (!r.contains(m)) r << m;
    }
    return r;
}

// =============================================================================
// RÉPONSE LOCALE (0 jeton)
// =============================================================================
ReponseAide Aide::repondre(const QString &question, const QString &module, int langue) const
{
    ReponseAide rep;
    const QStringList motsQ = mots(question);
    if (motsQ.isEmpty()) return rep;

    QSettings m = memoire();
    // une réponse de l'IA déjà bien notée pour cette question exacte : 0 jeton
    const QString cle = cleQuestion(question);
    const QString enCache = m.value("cacheIa/" + cle + suffixe(langue)).toString();
    // sujet déconseillé pour cette question précise (mal noté)
    const QStringList evites = m.value("evites/" + cle).toStringList();

    struct Candidat { QString id; double score; };
    QVector<Candidat> candidats;
    for (const SujetAide &s : sujets()) {
        const QStringList cles = mots(s.motsFr + ' ' + s.motsAr + ' ' + s.motsEn + ' ' + s.questionFr + ' ' + s.questionAr
                                      + ' ' + s.questionEn);
        double score = 0;
        for (const QString &mq : motsQ) {
            double meilleur = 0;
            for (const QString &mc : cles) meilleur = std::max(meilleur, ressemblance(mq, mc));
            score += meilleur;
            // ce que les notes ont appris (lien mot -> sujet, entre -3 et +3)
            score += m.value("appris/" + s.id + "/" + mq, 0.0).toDouble() * 0.5;
        }
        if (score <= 0) continue;
        score /= std::sqrt(double(motsQ.size()));   // les longues questions ne gagnent pas tout
        if (s.module == module) score += 0.25;      // la page affichée compte un peu
        const QStringList note = m.value("note/" + s.id).toString().split(',');
        if (note.size() == 2 && note[1].toInt() >= 3)   // moyenne des étoiles : bonus / malus léger
            score += (note[0].toDouble() / note[1].toDouble() - 3.0) * 0.08;
        if (evites.contains(s.id)) score -= 2.0;
        candidats.append({s.id, score});
    }
    std::sort(candidats.begin(), candidats.end(), [](const Candidat &a, const Candidat &b) { return a.score > b.score; });

    if (!enCache.isEmpty() && (candidats.isEmpty() || candidats.first().score < 1.2)) {
        rep.texte = enCache;
        rep.sujet = "ia";
        rep.sure = true;
        return rep;
    }
    if (candidats.isEmpty()) return rep;

    const Candidat &premier = candidats.first();
    rep.score = premier.score;
    rep.sujet = premier.id;
    rep.sure = premier.score >= 0.75
               && (candidats.size() < 2 || premier.score - candidats[1].score >= 0.15 || premier.score >= 1.4);
    if (premier.score >= 0.5) {
        const SujetAide *s = sujet(premier.id);
        rep.texte = remplirChiffres(choisir(langue, s->reponseFr, s->reponseAr, s->reponseEn));
    } else {
        rep.sujet.clear();
    }
    for (int i = rep.sujet.isEmpty() ? 0 : 1; i < candidats.size() && rep.suggestions.size() < 3; ++i)
        if (candidats[i].score >= 0.4) rep.suggestions << candidats[i].id;
    return rep;
}

ReponseAide Aide::repondreSujet(const QString &id, int langue) const
{
    ReponseAide rep;
    if (const SujetAide *s = sujet(id)) {
        rep.texte = remplirChiffres(choisir(langue, s->reponseFr, s->reponseAr, s->reponseEn));
        rep.sujet = id;
        rep.sure = true;
        rep.score = 9;
    }
    return rep;
}

// Chiffres en direct : seulement ceux que la réponse affiche (1 petite requête chacun)
QString Aide::remplirChiffres(QString texte) const
{
    if (!texte.contains('{')) return texte;
    static const QList<QPair<QString, QString>> requetes = {
        {"{produits}", "SELECT COUNT(*) FROM PRODUIT"},
        {"{rupture}", "SELECT COUNT(*) FROM PRODUIT WHERE NVL(QUANTITE, 0) <= 0"},
        {"{commandes}", "SELECT COUNT(*) FROM COMMANDE"},
        {"{preparation}", "SELECT COUNT(*) FROM COMMANDE WHERE STATUT = 'Préparation'"},
        {"{clients}", "SELECT COUNT(*) FROM CLIENTS"},
        {"{fournisseurs}", "SELECT COUNT(*) FROM FOURNISSEUR"},
        {"{employes}", "SELECT COUNT(*) FROM EMPLOYE"},
        {"{machines}", "SELECT COUNT(*) FROM EQUIPEMENT"},
    };
    const bool base = QSqlDatabase::database(QSqlDatabase::defaultConnection, false).isOpen();
    for (const auto &r : requetes) {
        if (!texte.contains(r.first)) continue;
        QString valeur = "?";
        if (base) {
            QSqlQuery q;
            if (q.exec(r.second) && q.next()) valeur = QString::number(q.value(0).toLongLong());
        }
        texte.replace(r.first, valeur);
    }
    return texte;
}

// =============================================================================
// APPRENTISSAGE AVEC LES NOTES
// =============================================================================
void Aide::noterEchange(const QString &question, const QString &sujetId, int etoiles)
{
    if (sujetId.isEmpty() || etoiles < 1) return;
    etoiles = std::clamp(etoiles, 1, 5);
    QSettings m = memoire();
    const QString cle = cleQuestion(question);
    const double delta = (etoiles - 3) / 2.0;   // 1 étoile = -1 ; 5 étoiles = +1

    if (sujetId == "ia") {
        if (etoiles <= 2) {   // mauvaise réponse de l'IA : on l'oublie, elle sera refaite
            m.remove("cacheIa/" + cle + "_fr");
            m.remove("cacheIa/" + cle + "_ar");
            m.remove("cacheIa/" + cle + "_en");
        }
    } else {
        for (const QString &mot : mots(question)) {
            const QString k = "appris/" + sujetId + "/" + mot;
            m.setValue(k, std::clamp(m.value(k, 0.0).toDouble() + delta, -3.0, 3.0));
        }
        const QStringList n = m.value("note/" + sujetId, "0,0").toString().split(',');
        const double somme = n.value(0).toDouble() + etoiles;
        const int nb = n.value(1).toInt() + 1;
        m.setValue("note/" + sujetId, QString("%1,%2").arg(somme).arg(nb));
        QStringList evites = m.value("evites/" + cle).toStringList();
        if (etoiles <= 2 && !evites.contains(sujetId)) evites << sujetId;
        if (etoiles >= 4) evites.removeAll(sujetId);
        m.setValue("evites/" + cle, evites);
    }
    if (etoiles <= 2) {   // gardée pour améliorer la base (les 50 dernières)
        QStringList aRevoir = m.value("aRevoir").toStringList();
        aRevoir.removeAll(question.trimmed());
        aRevoir.prepend(question.trimmed());
        while (aRevoir.size() > 50) aRevoir.removeLast();
        m.setValue("aRevoir", aRevoir);
    }
}

// =============================================================================
// IA GRATUITE (Hugging Face) : seulement quand la base ne sait pas
// =============================================================================
QString Aide::jeton() { return reglagesIa().value("jetonHf").toString().trimmed(); }
void Aide::setJeton(const QString &j) { reglagesIa().setValue("jetonHf", j.trimmed()); }

// Contexte court : la description de l'application + les 2 sujets les plus proches (peu de jetons)
QString Aide::contexteIa(const QString &question, int langue) const
{
    QString c = "Tu es « Darsan3aa chat bot », l'assistant de l'application desktop Dar el San3aa "
                "(usine de vêtements, Tunisie). Menu : Accueil, Employés, Produits (articles, saison par IA, "
                "couleurs hex, essayage virtuel, devis, catalogue), Commandes (ventes, livraison, factures, "
                "export Excel), Clients, Fournisseurs (achats, carte GPS), Équipements (planning, pièces, cadenas), "
                "Stock, Atelier (demandes de production). Profil en haut à droite : langue, sons, mode sombre. ";
    c += langue == 1 ? "Réponds en arabe, " : langue == 2 ? "Réponds en anglais, " : "Réponds en français, ";
    c += "en 4 phrases maximum, avec des étapes concrètes. N'invente pas de bouton : si tu ne sais pas, dis-le.";
    const ReponseAide proche = repondre(question, QString(), 0);
    QStringList ids = proche.suggestions;
    if (!proche.sujet.isEmpty() && proche.sujet != "ia") ids.prepend(proche.sujet);
    for (int i = 0; i < ids.size() && i < 2; ++i)
        if (const SujetAide *s = sujet(ids[i]))
            c += "\nInfo : " + QString(s->reponseFr).remove(QRegularExpression("<[^>]*>"));
    return c;
}

void Aide::demanderIa(const QString &question, const QString &module, int langue)
{
    Q_UNUSED(module);
    if (!iaDisponible()) {
        emit echecIa(choisir(langue, "Ajoutez le jeton Hugging Face gratuit (icône de clé en haut du chat).",
                             "أضف رمز Hugging Face المجاني (أيقونة المفتاح في الأعلى).",
                             "Add the free Hugging Face token (key icon at the top of the chat)."));
        return;
    }
    if (!m_reseau) m_reseau = new QNetworkAccessManager(this);
    appelerModele(question, contexteIa(question, langue), langue, 0);
}

void Aide::appelerModele(const QString &question, const QString &systeme, int langue, int essai)
{
    QStringList modeles = memoire().value("modeles").toString().split(',', Qt::SkipEmptyParts);
    if (modeles.isEmpty()) modeles = kModelesParDefaut;
    if (essai >= modeles.size()) {
        emit echecIa(choisir(langue, "L'IA n'est pas disponible pour le moment (quota gratuit ou connexion). Réessayez plus tard.",
                             "الذكاء الاصطناعي غير متاح الآن (حصة مجانية أو اتصال). أعد المحاولة لاحقا.",
                             "The AI is not available right now (free quota or connection). Try again later."));
        return;
    }
    QNetworkRequest req(QUrl("https://router.huggingface.co/v1/chat/completions"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Authorization", "Bearer " + jeton().toUtf8());
    req.setTransferTimeout(25000);
    const QJsonObject corps{
        {"model", modeles[essai].trimmed()},
        {"max_tokens", kJetonsMax},
        {"temperature", 0.3},
        {"messages", QJsonArray{QJsonObject{{"role", "system"}, {"content", systeme}},
                                QJsonObject{{"role", "user"}, {"content", question.left(400)}}}}};
    QNetworkReply *r = m_reseau->post(req, QJsonDocument(corps).toJson(QJsonDocument::Compact));
    connect(r, &QNetworkReply::finished, this, [this, r, question, systeme, langue, essai] {
        r->deleteLater();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
        QString texte = o["choices"].toArray().at(0).toObject()["message"].toObject()["content"].toString().trimmed();
        if (code == 401 || code == 403) {
            emit echecIa(choisir(langue, "Jeton Hugging Face refusé : vérifiez-le dans les réglages.",
                                 "رمز Hugging Face مرفوض: تحقّق منه في الإعدادات.",
                                 "Hugging Face token refused: check it in the settings."));
            return;
        }
        if (r->error() != QNetworkReply::NoError || texte.isEmpty()) {
            appelerModele(question, systeme, langue, essai + 1);   // modèle suivant
            return;
        }
        texte = texte.toHtmlEscaped();
        texte.replace(QRegularExpression("\\*\\*(.+?)\\*\\*"), "<b>\\1</b>");
        texte.replace('\n', "<br>");
        memoire().setValue("cacheIa/" + cleQuestion(question) + suffixe(langue), texte);
        emit reponseIa(texte, question);
    });
}
