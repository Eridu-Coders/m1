#include "m1C_interp.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1D_passages_panel.h"

#include <QPainter>
#include <QLocale>
#include <QDate>
#include <tuple>
#include <QResizeEvent>
#include <QRegularExpression>
#include <QGraphicsSceneDragDropEvent>
#include <QMimeData>
#include <QDrag>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsView>
#include <QVBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QUrl>
#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QScrollArea>
#include <QMap>
#include "m1B_archive.h"

/**
 * @file m1C_interp_generic.cpp
 * @brief generic subclasses of Interp: fields, roles, URLs, dustbin, contact IDs, persons, organizations
 */

/** --------------------------------------------------------------- FieldInterp ---------------------------------
 * @brief M1MidPlane::FieldInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::FieldInterp* M1MidPlane::FieldInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a FieldInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::FieldInterp* l_ret = nullptr;
    if(p_myself->isSimpleEdge() || p_myself->isSimpleVertex())
        l_ret = new FieldInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

/**
 * @brief M1MidPlane::FieldInterp::FieldInterp
 * @param p_myself
 */
M1MidPlane::FieldInterp::FieldInterp(M1Store::Item_lv2* p_myself) : Interp(p_myself){}

QString M1MidPlane::FieldInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("[%1] %2").arg(m_myself->dbgTypeShort()).arg(m_myself->text());
}

QIcon* M1MidPlane::FieldInterp::edgeIcon(const M1Store::Item_lv2* p_edge){
    static QIcon ls_field_icon(M1Env::CROOKED_ICON_PATH);
    return &ls_field_icon;
}
QIcon* M1MidPlane::FieldInterp::vertexIcon(const M1Store::Item_lv2* p_edge){
    static QIcon ls_field_icon(M1Env::FIELD_ICON_PATH);
    return &ls_field_icon;
}

/** --------------------------------------------------------------- RoleInterp ---------------------------------
 * @brief M1MidPlane::RoleInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::RoleInterp* M1MidPlane::RoleInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a RoleInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::RoleInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::ROLE_FLDR_SIID))
        l_ret = new RoleInterp(p_myself);
    M1_FUNC_EXIT
        return l_ret;
}

/**
 * @brief M1MidPlane::RoleInterp::RoleInterp
 * @param p_myself
 */
M1MidPlane::RoleInterp::RoleInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){
    M1Store::Item_lv2* l_author_edge = p_myself->find_edge_generic(M1Env::BLNGS_SIID, M1Env::PERS_TYPE_SIID);
    if(l_author_edge == nullptr)
        l_author_edge = p_myself->find_edge_generic(M1Env::BLNGS_SIID, M1Env::ORG_TYPE_SIID);
    m_author = M1MidPlane::Interp::getInterp(l_author_edge->getTarget_lv2());
}

/**
 * @brief M1MidPlane::RoleInterp::getlUtimateTarget
 * @param p_edge
 * @return
 */
/*
M1Store::Item_lv2* M1MidPlane::RoleInterp::getlUtimateTarget(const M1Store::Item_lv2* p_edge){
    if(p_edge->isOfType(M1Env::TEXT_WRITTEN_BY_SIID) || p_edge->isOfType(M1Env::DATA_SOURCE_FROM_SIID)){
        M1Store::Item_lv2* l_ultimate_target = m_myself->find_edge_generic(M1Store::BLNGS_SIID, M1Store::PERS_TYPE_SIID);
        if(l_ultimate_target == nullptr) l_ultimate_target = m_myself->find_edge_generic(M1Store::BLNGS_SIID, M1Env::ORG_TYPE_SIID);
        return l_ultimate_target->getTarget_lv2();
    }
    else return nullptr;
}*/

/**
 * @brief M1MidPlane::RoleInterp::vertexIcon
 * @param p_edge
 * @return
 */
QIcon* M1MidPlane::RoleInterp::vertexIcon(const M1Store::Item_lv2* p_edge){
    return m_author->vertexIcon(p_edge);
}

/**
 * @brief M1MidPlane::RoleInterp::inTreeDisplayText
 * @param p_edge
 * @return
 */
QString M1MidPlane::RoleInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return m_author->inTreeDisplayText(p_edge) + QString(" (%1)").arg(m_myself->text());
}
// QString M1MidPlane::RoleInterp::getHtmlVirtual(const M1Store::Item_lv2* p_edge){}

/** --------------------------------------------------------------- UrlInterp ---------------------------------
 * @brief M1MidPlane::UrlInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::UrlInterp* M1MidPlane::UrlInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a WfWUnit? %1").arg(p_myself->dbgShort()))
    M1MidPlane::UrlInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_URL_LINK_SIID))
        l_ret = new UrlInterp(p_myself);
    M1_FUNC_EXIT
        return l_ret;
}

M1MidPlane::UrlInterp::UrlInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

QString M1MidPlane::UrlInterp::getHtmlVirtual(){
    return m_myself->text();
}

/** --------------------------------------------------------------- where_to_go (base) ---------------------------------
 * @brief default navigation target of a row: the vertex itself (OccurInterp overrides it)
 */
M1Store::Item_lv2* M1UI::TreeRow::where_to_go(){
    return m_target->where_to_go(m_edge);
}
M1Store::Item_lv2* M1MidPlane::Interp::where_to_go(const M1Store::Item_lv2* p_edge){
    return m_myself;
}

/** --------------------------------------------------------------- DustbinInterp ---------------------------------
 * @brief M1MidPlane::DustbinInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::DustbinInterp* M1MidPlane::DustbinInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a DustbinInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::DustbinInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->specialItemId() == M1Env::DUSTBIN_SIID)
        l_ret = new DustbinInterp(p_myself);
    M1_FUNC_EXIT
        return l_ret;
}

/**
 * @brief M1MidPlane::DustbinInterp::cm_dustbin_icon
 * @return
 */
QIcon M1MidPlane::DustbinInterp::cm_dustbin_icon(M1Env::DUSTBIN_ICON_PATH);

/**
 * @brief M1MidPlane::DustbinInterp::DustbinInterp
 * @param p_myself
 */
M1MidPlane::DustbinInterp::DustbinInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief M1MidPlane::DustbinInterp::inTreeDisplayText
 * @param p_edge
 * @return
 */
QString M1MidPlane::DustbinInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    int l_in_can_count = 0;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isDead() || l_it.at()->isOfType(M1Env::AUTO_SIID) || l_it.at()->isOfType(M1Env::BLNGS_SIID))
            continue;
        else
            l_in_can_count += 1;
    return QString("[%1] Dustbin").arg(l_in_can_count);
}

/** --------------------------------------------------------------- ContactIdInterp ---------------------------------
 * @brief list of phone country codes, one entry per distinct dialing code (loaded by loadCountryCodes())
 */
QList<M1MidPlane::PhoneCountryCode> M1MidPlane::ContactIdInterp::cm_country_codes;

/**
 * @brief Load the phone country codes list from STORE_DATA_PATH/COUNTRY_CODES_FILE (called from Interp::init() at startup)
 *
 * Countries sharing the same dialing code (+1, +7, +44, ...) are grouped into a single entry so that the
 * value stored in PHNCC fields (the dialing code) always maps back to exactly one combo box entry.
 */
void M1MidPlane::ContactIdInterp::loadCountryCodes(){
    cm_country_codes.clear();

    QString l_path = QString("%1/%2").arg(M1Store::STORE_DATA_PATH).arg(M1Store::COUNTRY_CODES_FILE);
    QFile l_file(l_path);
    if(!l_file.open(QIODevice::ReadOnly | QIODevice::Text)){
        qWarning() << "Cannot open phone country codes file:" << l_path;
        return;
    }
    QJsonParseError l_error;
    QJsonDocument l_doc = QJsonDocument::fromJson(l_file.readAll(), &l_error);
    if(l_doc.isNull()){
        qWarning() << "Cannot parse phone country codes file:" << l_path << l_error.errorString();
        return;
    }

    // dialing code --> list of country names
    QMap<QString, QStringList> l_code_2_names;
    for(const QJsonValue& l_val : l_doc.object().value("countries").toArray()){
        QJsonObject l_country = l_val.toObject();
        QString l_code = l_country.value("code").toString();
        if(l_code.length() > 0) l_code_2_names[l_code].append(l_country.value("name").toString());
    }
    for(auto l_it = l_code_2_names.cbegin(); l_it != l_code_2_names.cend(); ++l_it){
        QStringList l_names = l_it.value();
        l_names.sort(Qt::CaseInsensitive);
        cm_country_codes.append({l_it.key(), l_names.join(", ")});
    }
    // sorted by country name(s) for display in combo boxes
    std::sort(cm_country_codes.begin(), cm_country_codes.end(),
              [](const PhoneCountryCode& a, const PhoneCountryCode& b){return a.m_label.compare(b.m_label, Qt::CaseInsensitive) < 0;});

    qCDebug(g_cat_interp_base) << "Phone country codes loaded:" << cm_country_codes.size();
}

/**
 * @brief Contact ID subtypes (SIID + display label), in display order
 *
 * Built on first call because the SIID pseudo-constants are only set after store set-up
 */
const QList<std::pair<M1Env::SpecialItemID, QString>>& M1MidPlane::ContactIdInterp::subtypes(){
    static QList<std::pair<M1Env::SpecialItemID, QString>> ls_subtypes{
        {M1Env::CTC_EMAIL_SIID,     "E-mail"},
        {M1Env::CTC_PHONE_SIID,     "Phone Number"},
        {M1Env::CTC_DISCORD_SIID,   "Discord ID"},
        {M1Env::CTC_FACEBOOK_SIID,  "Facebook URL"},
        {M1Env::CTC_SNAPCHAT_SIID,  "SnapChat URL"},
        {M1Env::CTC_INSTAGRAM_SIID, "Instagram URL"},
        {M1Env::CTC_WECHAT_SIID,    "WeChat URL"},
        {M1Env::CTC_LINKEDIN_SIID,  "LinkedIn URL"},
        {M1Env::CTC_X_SIID,         "X URL"},
        {M1Env::CTC_YOUTUBE_SIID,   "YouTube URL"},
        {M1Env::CTC_SUBSTACK_SIID,  "Substack URL"},
    };
    return ls_subtypes;
}

bool M1MidPlane::ContactIdInterp::isUrlSubtype(const M1Env::SpecialItemID p_subtype){
    return p_subtype != M1Env::CTC_EMAIL_SIID && p_subtype != M1Env::CTC_PHONE_SIID && p_subtype != M1Env::CTC_DISCORD_SIID;
}

M1Env::SpecialItemID M1MidPlane::ContactIdInterp::subtypeOf(const M1Store::Item_lv2* p_contact){
    for(const auto& l_st : subtypes())
        if(p_contact->isOfType(l_st.first)) return l_st.first;
    return M1Env::G_VOID_SI_ID;
}

QString M1MidPlane::ContactIdInterp::subtypeLabel(const M1Env::SpecialItemID p_subtype){
    for(const auto& l_st : subtypes())
        if(l_st.first == p_subtype) return l_st.second;
    return "Contact ID";
}

M1MidPlane::ContactIdInterp* M1MidPlane::ContactIdInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a ContactIdInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::ContactIdInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::CONTACT_ID_SIID))
        l_ret = new ContactIdInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::ContactIdInterp::ContactIdInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief label of the node, preceded by the country code and followed by the messaging app letters for phone numbers
 */
QString M1MidPlane::ContactIdInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    if(!m_myself->isOfType(M1Env::CTC_PHONE_SIID)) return m_myself->text();

    QStringList l_parts;
    QString l_cc = m_myself->getField(M1Env::PHONE_COUNTRY_CODE_SIID);
    if(l_cc.length() > 0) l_parts.append(l_cc);
    l_parts.append(m_myself->text());
    QString l_links = m_myself->getField(M1Env::PHONE_MSG_LINKS_SIID);
    if(l_links.length() > 0) l_parts.append(l_links);
    return l_parts.join(" ");
}

QIcon* M1MidPlane::ContactIdInterp::vertexIcon(const M1Store::Item_lv2* p_edge){
    static QIcon ls_contact_icon(M1Env::CONTACT_ID_ICON_PATH);
    return &ls_contact_icon;
}

/**
 * @brief URL contact IDs --> the URL itself (displayed in the browser by Interp::getHtml(), like UrlInterp)
 */
QString M1MidPlane::ContactIdInterp::getHtmlVirtual(){
    if(m_myself->isOfType(M1Env::TEXT_URL_LINK_SIID)) return m_myself->text();
    return QString("<p><b>%1</b>: %2</p>\n")
        .arg(subtypeLabel(subtypeOf(m_myself)))
        .arg(inTreeDisplayText(nullptr).toHtmlEscaped());
}

/** --------------------------------------------------------------- ContactOwnerInterp ---------------------------------
 * @brief helper: set a simple edge field or remove it if the new value is empty
 */
static void setOrClearField(M1Store::Item_lv2* p_item, const M1Env::SpecialItemID p_field_type, const QString& p_value){
    M1Store::Item_lv2* l_field_edge = p_item->getFieldEdge(p_field_type);
    if(p_value.length() == 0){
        if(l_field_edge != nullptr) l_field_edge->unlinkEdge();
    }
    else if(l_field_edge == nullptr || l_field_edge->text() != p_value)
        p_item->setFieldEdge(p_value, p_field_type);
}

/// the 4 messaging apps a phone number can be linked to (letter stored in MSGLK, checkbox label)
static const QList<std::pair<QChar, QString>> g_msg_apps{
    {'W', "WhatsApp"}, {'T', "Telegram"}, {'S', "Signal"}, {'V', "Viber"}
};

/**
 * @brief Constructor
 * @param p_myself the node owning the Contact IDs
 */
M1MidPlane::ContactOwnerInterp::ContactOwnerInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief The Contact IDs of the node as a HTML table
 * @return the table, "" if there are none
 */
QString M1MidPlane::ContactOwnerInterp::contactsHtml() const{
    QStringList l_contacts;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) && l_it.at()->getTarget_lv2()->isOfType(M1Env::CONTACT_ID_SIID)){
            std::shared_ptr<Interp> l_contact_interp = getInterp(l_it.at()->getTarget_lv2());
            M1Store::Item_lv2* l_contact = l_it.at()->getTarget_lv2();
            QString l_text = l_contact_interp->inTreeDisplayText(l_it.at()).toHtmlEscaped();
            if(l_contact->isOfType(M1Env::TEXT_URL_LINK_SIID))
                l_text = QString("<a href=\"%1\">%2</a>").arg(QString(l_contact->text()).toHtmlEscaped()).arg(l_text);
            l_contacts.append(QString("<tr><td>%1</td><td>:</td><td>%2</td></tr>")
                                  .arg(ContactIdInterp::subtypeLabel(ContactIdInterp::subtypeOf(l_contact)))
                                  .arg(l_text));
        }
    return l_contacts.isEmpty() ? QString() : QString("<table>\n%1\n</table>\n").arg(l_contacts.join("\n"));
}

/**
 * @brief "Contact IDs" part of the edit form: list of contact IDs (edit/delete) and contact ID creation. m_form must be set
 * @return the group box, to be placed in the form
 */
QWidget* M1MidPlane::ContactOwnerInterp::contactsBox(){
    QGroupBox* l_contacts_box = new QGroupBox("Contact IDs", m_form);
    QVBoxLayout* l_contacts_box_layout = new QVBoxLayout();
    l_contacts_box->setLayout(l_contacts_box_layout);

    QWidget* l_contacts_widget = new QWidget(l_contacts_box);
    m_contacts_layout = new QVBoxLayout();
    m_contacts_layout->setContentsMargins(0, 0, 0, 0);
    l_contacts_widget->setLayout(m_contacts_layout);
    l_contacts_box_layout->addWidget(l_contacts_widget);

    // new contact ID bar
    QWidget* l_add_bar = new QWidget(l_contacts_box);
    QHBoxLayout* l_add_layout = new QHBoxLayout();
    l_add_layout->setContentsMargins(0, 0, 0, 0);
    l_add_bar->setLayout(l_add_layout);
    m_new_contact_type = new QComboBox(l_add_bar);
    for(const auto& l_st : ContactIdInterp::subtypes())
        m_new_contact_type->addItem(l_st.second, QVariant::fromValue(static_cast<unsigned int>(l_st.first)));
    QPushButton* l_add_btn = new QPushButton("Add Contact ID", l_add_bar);
    l_add_layout->addWidget(m_new_contact_type);
    l_add_layout->addWidget(l_add_btn);
    l_add_layout->addStretch(1);
    l_contacts_box_layout->addWidget(l_add_bar);
    QObject::connect(l_add_btn, &QPushButton::clicked, this, &M1MidPlane::ContactOwnerInterp::add_contact);

    populateContacts();
    return l_contacts_box;
}

/**
 * @brief (re)build the contact ID rows of the edit form from the graph
 */
void M1MidPlane::ContactOwnerInterp::populateContacts(){
    if(m_form.isNull() || m_contacts_layout == nullptr) return;

    // remove existing rows (deleteLater bc this may be called from a slot triggered by one of their buttons)
    while(QLayoutItem* l_item = m_contacts_layout->takeAt(0)){
        if(l_item->widget() != nullptr) l_item->widget()->deleteLater();
        delete l_item;
    }
    m_contact_rows.clear();

    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next()){
        M1Store::Item_lv2* l_edge = l_it.at();
        if(!(l_edge->isFullEdge() && !l_edge->isDead() && l_edge->isOfType(M1Env::OWNS_SIID) && l_edge->getTarget_lv2()->isOfType(M1Env::CONTACT_ID_SIID))) continue;

        ContactRow l_row;
        l_row.m_edge = l_edge;
        l_row.m_contact = l_edge->getTarget_lv2();
        M1Env::SpecialItemID l_subtype = ContactIdInterp::subtypeOf(l_row.m_contact);

        QWidget* l_row_widget = new QWidget();
        QHBoxLayout* l_row_layout = new QHBoxLayout();
        l_row_layout->setContentsMargins(0, 0, 0, 0);
        l_row_widget->setLayout(l_row_layout);

        QLabel* l_type_label = new QLabel(ContactIdInterp::subtypeLabel(l_subtype), l_row_widget);
        l_type_label->setMinimumWidth(100);
        l_row_layout->addWidget(l_type_label);

        if(l_subtype == M1Env::CTC_PHONE_SIID){
            l_row.m_country = new QComboBox(l_row_widget);
            l_row.m_country->addItem("(no country code)", QString());
            QString l_cc = l_row.m_contact->getField(M1Env::PHONE_COUNTRY_CODE_SIID);
            int l_cc_index = 0;
            for(const PhoneCountryCode& l_pcc : ContactIdInterp::countryCodes()){
                l_row.m_country->addItem(QString("%1 (%2)").arg(l_pcc.m_label).arg(l_pcc.m_code), l_pcc.m_code);
                if(l_pcc.m_code == l_cc) l_cc_index = l_row.m_country->count() - 1;
            }
            // value not in the list (e.g. list changed) --> keep it anyway
            if(l_cc.length() > 0 && l_cc_index == 0){
                l_row.m_country->addItem(l_cc, l_cc);
                l_cc_index = l_row.m_country->count() - 1;
            }
            l_row.m_country->setCurrentIndex(l_cc_index);
            l_row.m_country->setMaximumWidth(220);
            l_row_layout->addWidget(l_row.m_country);
        }

        l_row.m_value = new QLineEdit(l_row.m_contact->text(), l_row_widget);
        l_row_layout->addWidget(l_row.m_value, 1);

        if(l_subtype == M1Env::CTC_PHONE_SIID){
            QString l_links = l_row.m_contact->getField(M1Env::PHONE_MSG_LINKS_SIID);
            for(const auto& l_app : g_msg_apps){
                QCheckBox* l_cb = new QCheckBox(l_app.second, l_row_widget);
                l_cb->setChecked(l_links.contains(l_app.first));
                l_row_layout->addWidget(l_cb);
                l_row.m_msg_links.append(l_cb);
            }
        }

        QPushButton* l_del_btn = new QPushButton("Delete", l_row_widget);
        l_row_layout->addWidget(l_del_btn);
        QObject::connect(l_del_btn, &QPushButton::clicked, this, [this, l_edge](){delete_contact(l_edge);});

        m_contacts_layout->addWidget(l_row_widget);
        m_contact_rows.push_back(l_row);
    }
}

/**
 * @brief write the contents of the contact ID rows into the graph
 */
void M1MidPlane::ContactOwnerInterp::saveContactRows(){
    for(const ContactRow& l_row : m_contact_rows){
        QString l_value = l_row.m_value->text().trimmed();
        if(l_value != l_row.m_contact->text()) l_row.m_contact->setText_lv1(l_value);

        if(l_row.m_country != nullptr)
            setOrClearField(l_row.m_contact, M1Env::PHONE_COUNTRY_CODE_SIID, l_row.m_country->currentData().toString());

        if(l_row.m_msg_links.size() > 0){
            QString l_links;
            for(int i = 0; i < l_row.m_msg_links.size(); i++)
                if(l_row.m_msg_links[i]->isChecked()) l_links += g_msg_apps[i].first;
            setOrClearField(l_row.m_contact, M1Env::PHONE_MSG_LINKS_SIID, l_links);
        }
    }
}

/**
 * @brief full tree rebuild (structural change: contact ID added or removed)
 */
void M1MidPlane::ContactOwnerInterp::refreshTree(){
    if(m_tree_row != nullptr) emit m_tree_row->gotoVertex(nullptr, m_tree_row);
}

/**
 * @brief Add Contact ID button: creates a new (empty) contact ID of the selected subtype, owned by this node
 *
 * Pending edits in the form are saved first, since the form is rebuilt.
 */
void M1MidPlane::ContactOwnerInterp::add_contact(){
    M1Store::Transaction l_archive_tx("Add contact ID");
    if(m_form.isNull()) return;
    M1Env::SpecialItemID l_subtype = static_cast<M1Env::SpecialItemID>(m_new_contact_type->currentData().toUInt());
    qCDebug(g_cat_interp_base).noquote() << "Adding contact ID" << ContactIdInterp::subtypeLabel(l_subtype) << "to" << m_myself->dbgShort();

    saveContactRows();

    // OWNS edge (+ BLNGS reciprocal) from this node to the new contact ID, at the bottom of the edge list
    M1Store::Item_lv2* l_contact = m_myself->create_descendant(M1Env::OWNS_SIID, "", M1Env::CONTACT_ID_SIID, M1Store::InsertionPoint::at_bottom);
    l_contact->setType(l_subtype);
    if(ContactIdInterp::isUrlSubtype(l_subtype)) l_contact->setType(M1Env::TEXT_URL_LINK_SIID);

    populateContacts();
    if(m_contact_rows.size() > 0) m_contact_rows.back().m_value->setFocus();
    refreshTree();
}

/**
 * @brief Delete button of a contact ID row: the OWNS edge (and its BLNGS reciprocal) between this node and the contact ID is marked dead (EDGE_DEAD)
 * @param p_edge the OWNS edge from this node to the contact ID
 */
void M1MidPlane::ContactOwnerInterp::delete_contact(M1Store::Item_lv2* p_edge){
    M1Store::Transaction l_archive_tx("Delete contact ID");
    if(m_form.isNull()) return;
    M1Store::Item_lv2* l_contact = p_edge->getTarget_lv2();

    if(QMessageBox::question(m_form, "Delete Contact ID",
                              QString("Delete %1 \"%2\"?")
                                  .arg(ContactIdInterp::subtypeLabel(ContactIdInterp::subtypeOf(l_contact)))
                                  .arg(l_contact->text())) != QMessageBox::Yes)
        return;

    qCDebug(g_cat_interp_base).noquote() << "Deleting contact ID" << l_contact->dbgShort() << "from" << m_myself->dbgShort();
    saveContactRows();

    p_edge->deleteEdge();

    populateContacts();
    refreshTree();
}

/** --------------------------------------------------------------- PersonInterp ---------------------------------
 * @brief PersonInterp for PERSN nodes
 */
M1MidPlane::PersonInterp* M1MidPlane::PersonInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a PersonInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::PersonInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::PERS_TYPE_SIID))
        l_ret = new PersonInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::PersonInterp::PersonInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::ContactOwnerInterp::ContactOwnerInterp(p_myself){}

bool M1MidPlane::PersonInterp::cm_full_mode = false;

/**
 * @brief Honorific First Regnal Patronymic "Nickname" Last Generational Toponymic [Aliases], Title (birth–death)
 *
 * Only non-empty fields are included. Middle names are not displayed (only in the edit form). Dates: "(b–d)", "(b. b)" or "(d. d)"
 * Static so that it can be used without an Interp (e.g. TEI importer lexicon entry labels)
 *
 * @param p_person the Person node
 */
QString M1MidPlane::PersonInterp::namesText(const M1Store::Item_lv2* p_person){
    QStringList l_parts;
    for(const M1Env::SpecialItemID l_field : {M1Env::PERS_HONORIFIC_SIID, M1Env::PERS_FIRST_NAME_SIID,
                                             M1Env::PERS_REGNAL_SIID, M1Env::PERS_PATRONYMIC_SIID, M1Env::PERS_NICKNAME_SIID,
                                             M1Env::PERS_LAST_NAME_SIID, M1Env::PERS_GENERATIONAL_SIID, M1Env::PERS_TOPONYMIC_SIID,
                                             M1Env::PERS_ALIAS_SIID}){
        QString l_val = p_person->getField(l_field);
        if(l_val.length() > 0)
            l_parts.append(l_field == M1Env::PERS_NICKNAME_SIID ? QString("\"%1\"").arg(l_val) :
                           l_field == M1Env::PERS_ALIAS_SIID ? QString("[%1]").arg(l_val) : l_val);
    }
    QString l_ret = l_parts.join(" ");

    QString l_title = p_person->getField(M1Env::PERS_TITLE_SIID);
    if(l_title.length() > 0) l_ret = l_ret.length() > 0 ? QString("%1, %2").arg(l_ret).arg(l_title) : l_title;

    QString l_birth = localizedDates(p_person->getField(M1Env::PERS_BIRTH_DATE_SIID));
    QString l_death = localizedDates(p_person->getField(M1Env::PERS_DEATH_DATE_SIID));
    QString l_dates;
    if(l_birth.length() > 0 && l_death.length() > 0) l_dates = QString("%1–%2").arg(l_birth).arg(l_death);
    else if(l_birth.length() > 0) l_dates = QString("b. %1").arg(l_birth);
    else if(l_death.length() > 0) l_dates = QString("d. %1").arg(l_death);
    if(l_dates.length() > 0) l_ret = l_ret.length() > 0 ? QString("%1 (%2)").arg(l_ret).arg(l_dates) : QString("(%1)").arg(l_dates);

    return l_ret;
}

/**
 * @brief First and last names of a Person node (middle names hidden); its label if they are both empty
 *
 * Used where a Person is referred to by name only (text and work authors, see TextInterp::authorText())
 *
 * @param p_person the Person node
 * @return the name
 */
QString M1MidPlane::PersonInterp::shortName(const M1Store::Item_lv2* p_person){
    QStringList l_parts;
    for(const M1Env::SpecialItemID l_field : {M1Env::PERS_FIRST_NAME_SIID, M1Env::PERS_LAST_NAME_SIID}){
        QString l_val = p_person->getField(l_field);
        if(l_val.length() > 0) l_parts.append(l_val);
    }
    return l_parts.isEmpty() ? QString(p_person->text()) : l_parts.join(" ");
}

/**
 * @brief Rewrite the ISO dates (Y-MM-DD or Y-MM, as produced by the TEI importer from @when) found in a date field text
 * according to the current locale
 *
 * - Y-MM-DD: locale short date format, with the year written in full and unpadded ("565-11-14" --> "14/11/565" in fr_FR,
 *   "11/14/565" in en_US), since the locale short format may have a 2-digit year
 * - Y-MM: locale month name + year ("1209-02" --> "février 1209" / "February 1209")
 *
 * Anything else ("c. 1810 BCE", "23/24 CE", invalid dates, ...) is left as is.
 *
 * @param p_text date field text
 * @return the text with its ISO dates localized
 */
QString M1MidPlane::PersonInterp::localizedDates(const QString& p_text){
    static const QRegularExpression ls_re_iso(R"((?<![\d-])(\d{1,4})-(\d{1,2})(?:-(\d{1,2}))?(?![\d-]))");
    static const QRegularExpression ls_re_year_token("y+");

    QLocale l_locale;
    QString l_ret;
    int l_last = 0;
    QRegularExpressionMatchIterator l_it = ls_re_iso.globalMatch(p_text);
    while(l_it.hasNext()){
        QRegularExpressionMatch l_m = l_it.next();
        int l_year = l_m.captured(1).toInt();
        int l_month = l_m.captured(2).toInt();
        QString l_localized;
        if(l_m.captured(3).length() > 0){
            QDate l_date(l_year, l_month, l_m.captured(3).toInt());
            if(l_date.isValid() && l_year > 0){
                // year as a quoted literal: full and unpadded whatever the locale format says
                QString l_format = l_locale.dateFormat(QLocale::ShortFormat);
                l_format.replace(ls_re_year_token, QString("'%1'").arg(l_year));
                l_localized = l_locale.toString(l_date, l_format);
            }
        }
        else if(l_month >= 1 && l_month <= 12 && l_year > 0)
            l_localized = QString("%1 %2").arg(l_locale.standaloneMonthName(l_month, QLocale::LongFormat)).arg(l_year);

        if(l_localized.length() > 0){
            l_ret += p_text.mid(l_last, l_m.capturedStart() - l_last) + l_localized;
            l_last = l_m.capturedEnd();
        }
    }
    return l_ret + p_text.mid(l_last);
}

/**
 * @brief names (see namesText()) followed by the node label, if any, after an em dash
 */
QString M1MidPlane::PersonInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    QString l_names = namesText();
    QString l_label = m_myself->text();
    if(l_names.length() == 0) return l_label;
    if(l_label.length() == 0) return l_names;
    return QString("%1 — %2").arg(l_names).arg(l_label);
}

QString M1MidPlane::PersonInterp::getHtmlVirtual(){
    return QString("<h4>%1</h4>\n").arg(inTreeDisplayText(nullptr).toHtmlEscaped()) + contactsHtml();
}

/**
 * @brief Edit form: label + name fields, list of contact IDs (edit/delete) and contact ID creation
 */
QWidget *M1MidPlane::PersonInterp::get_edit_widget(){
    qCDebug(g_cat_interp_base).noquote() << QString("PersonInterp get_edit_widget()") << m_myself->dbgShort();

    QWidget* l_panel_widget = new QWidget();
    m_form = l_panel_widget;
    QVBoxLayout* l_panel_layout = new QVBoxLayout();
    l_panel_widget->setLayout(l_panel_layout);

    // button bar
    QWidget* l_button_bar = new QWidget(l_panel_widget);
    QHBoxLayout* l_bar_layout = new QHBoxLayout();
    l_bar_layout->setContentsMargins(0, 0, 0, 0);
    l_button_bar->setLayout(l_bar_layout);
    QPushButton* l_save_btn = new QPushButton("Save", l_button_bar);
    l_bar_layout->addWidget(l_save_btn);
    // short/full toggle (checked = full)
    m_mode_btn = new QPushButton(l_button_bar);
    m_mode_btn->setCheckable(true);
    l_bar_layout->addWidget(m_mode_btn);
    l_bar_layout->addStretch(1);
    l_panel_layout->addWidget(l_button_bar);
    QObject::connect(l_save_btn, &QPushButton::clicked, this, &M1MidPlane::PersonInterp::save_person);

    // names
    QGroupBox* l_names_box = new QGroupBox("Names", l_panel_widget);
    m_names_layout = new QFormLayout();
    l_names_box->setLayout(m_names_layout);
    m_full_only_edits.clear();
    m_label_edit = new QLineEdit(m_myself->text(), l_names_box);
    m_names_layout->addRow("Label", m_label_edit);
    m_full_only_edits.append(m_label_edit);
    m_name_edits.clear();
    // third member: displayed in short mode as well
    for(const auto& l_field : QList<std::tuple<M1Env::SpecialItemID, QString, bool>>{
                                {M1Env::PERS_HONORIFIC_SIID, "Honorific", false},
                                {M1Env::PERS_FIRST_NAME_SIID, "First name / praenomen", true},
                                {M1Env::PERS_MIDDLE_NAME_SIID, "Middle name(s)", true},
                                {M1Env::PERS_REGNAL_SIID, "Regnal number", false},
                                {M1Env::PERS_PATRONYMIC_SIID, "Patronymic", false},
                                {M1Env::PERS_NICKNAME_SIID, "Nickname / cognomen / epithet", false},
                                {M1Env::PERS_LAST_NAME_SIID, "Last name / nomen", true},
                                {M1Env::PERS_GENERATIONAL_SIID, "Generational suffix", false},
                                {M1Env::PERS_TOPONYMIC_SIID, "Toponymic byname", false},
                                {M1Env::PERS_ALIAS_SIID, "Alias(es)", false},
                                {M1Env::PERS_TITLE_SIID, "Title", false},
                                {M1Env::PERS_BIRTH_DATE_SIID, "Birth date", false},
                                {M1Env::PERS_DEATH_DATE_SIID, "Death date", false},
                                // NMTMK: TEI key (@xml:id) used to match <name>/<author> references to this person
                                {M1Env::TEI_NAME_TERM_KEY_SIID, "Key", false}}){
        QLineEdit* l_edit = new QLineEdit(m_myself->getField(std::get<0>(l_field)), l_names_box);
        m_names_layout->addRow(std::get<1>(l_field), l_edit);
        m_name_edits.append({std::get<0>(l_field), l_edit});
        if(! std::get<2>(l_field)) m_full_only_edits.append(l_edit);
    }
    l_panel_layout->addWidget(l_names_box);
    QObject::connect(m_mode_btn, &QPushButton::toggled, this, &M1MidPlane::PersonInterp::toggle_mode);
    m_mode_btn->setChecked(cm_full_mode);
    toggle_mode(cm_full_mode);

    l_panel_layout->addWidget(contactsBox());
    l_panel_layout->addStretch(1);

    // the form may be bigger than the edit tab
    QScrollArea* l_scroll = new QScrollArea();
    l_scroll->setWidgetResizable(true);
    l_scroll->setWidget(l_panel_widget);
    return l_scroll;
}

/**
 * @brief Save button: label, name fields and contact IDs
 */
void M1MidPlane::PersonInterp::save_person(){
    M1Store::Transaction l_archive_tx("Save person");
    qCDebug(g_cat_interp_base).noquote() << "Saving Person" << m_myself->dbgShort();
    if(m_form.isNull()) return;

    QString l_label = m_label_edit->text().trimmed();
    if(l_label != m_myself->text()) m_myself->setText_lv1(l_label);
    for(const auto& l_name : m_name_edits)
        setOrClearField(m_myself, l_name.first, l_name.second->text().trimmed());

    saveContactRows();
    // label + all the fields (not the contact IDs, which are owned nodes), for the person searches (e.g. "Add Author")
    m_myself->updateSearchStringFromFields();

    if(m_tree_row != nullptr) m_tree_row->performPostUpdate();
}

/**
 * @brief Short/Full toggle: in short mode only first, middle and last names are displayed (and thus editable)
 *
 * Hidden fields keep their values and are saved unchanged
 */
void M1MidPlane::PersonInterp::toggle_mode(bool p_full){
    if(m_form.isNull()) return;
    cm_full_mode = p_full;
    m_mode_btn->setText(p_full ? "Full" : "Short");
    m_mode_btn->setToolTip(p_full ? "Full mode: all fields. Click for short mode (first, middle and last names only)"
                                  : "Short mode: first, middle and last names only. Click for full mode (all fields)");
    for(QWidget* l_edit : m_full_only_edits)
        m_names_layout->setRowVisible(l_edit, p_full);
}

/** --------------------------------------------------------------- OrgInterp ---------------------------------
 * @brief OrgInterp for ORGN_ nodes
 */
M1MidPlane::OrgInterp* M1MidPlane::OrgInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be an OrgInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::OrgInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::ORG_TYPE_SIID))
        l_ret = new OrgInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::OrgInterp::OrgInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::ContactOwnerInterp::ContactOwnerInterp(p_myself){}

/**
 * @brief Name of an organization: its label, or its key if it has none
 */
QString M1MidPlane::OrgInterp::displayName(const M1Store::Item_lv2* p_org){
    const QString l_label = QString(p_org->text()).trimmed();
    return l_label.isEmpty() ? p_org->getField(M1Env::TEI_NAME_TERM_KEY_SIID) : l_label;
}

/**
 * @brief Direct sub-organizations of an organization: ORGN_ targets of its live OWNS edges, in edge order
 */
QList<M1Store::Item_lv2*> M1MidPlane::OrgInterp::subOrgs(const M1Store::Item_lv2* p_org){
    QList<M1Store::Item_lv2*> l_ret;
    for(M1Store::Item_lv2_iterator l_it = p_org->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::ORG_TYPE_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/**
 * @brief Alternate names of an organization: ORGN_ targets of its live EQV_1 edges, in edge order
 */
QList<M1Store::Item_lv2*> M1MidPlane::OrgInterp::alternateNames(const M1Store::Item_lv2* p_org){
    QList<M1Store::Item_lv2*> l_ret;
    for(M1Store::Item_lv2_iterator l_it = p_org->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::EQUIVALENT_1_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::ORG_TYPE_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    return l_ret;
}

/**
 * @brief The top organization of an organization: the last one met going up from sub-organization to (first) owner
 * @param p_org the organization
 * @return the top organization, p_org itself if no organization owns it
 */
M1Store::Item_lv2* M1MidPlane::OrgInterp::topOrg(M1Store::Item_lv2* p_org){
    QSet<M1Env::ItemID> l_seen;     // stops the cycles there may be in the graph
    M1Store::Item_lv2* l_cur = p_org;
    while(true){
        l_seen.insert(l_cur->item_id());
        M1Store::Item_lv2* l_parent = nullptr;
        for(M1Store::Item_lv2_iterator l_it = l_cur->getIteratorTop(); !l_it.beyondEnd() && l_parent == nullptr; l_it.next())
            if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID) && l_it.at()->hasReciprocal() &&
               l_it.at()->getReciprocalEdge_lv2()->isOfType(M1Env::OWNS_SIID) && l_it.at()->getTarget_lv2()->isOfType(M1Env::ORG_TYPE_SIID))
                l_parent = l_it.at()->getTarget_lv2();
        if(l_parent == nullptr || l_seen.contains(l_parent->item_id())) return l_cur;
        l_cur = l_parent;
    }
}

/**
 * @brief "Name [type]", or "Name [type, language]" for the alternate names
 */
QString M1MidPlane::OrgInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    QStringList l_tags;
    for(const M1Env::SpecialItemID l_field : {M1Env::TEI_TYPE_ATTR_SIID, M1Env::TEI_LANG_ATTR_SIID}){
        const QString l_value = m_myself->getField(l_field);
        if(l_value.length() > 0) l_tags.append(l_value);
    }
    return l_tags.isEmpty() ? displayName(m_myself) : QString("%1 [%2]").arg(displayName(m_myself), l_tags.join(", "));
}

/**
 * @brief Name, description, other fields, alternate names, sub-organizations (links to their nodes) and Contact IDs
 */
QString M1MidPlane::OrgInterp::getHtmlVirtual(){
    QString l_html = QString("<h4>%1</h4>\n").arg(inTreeDisplayText(nullptr).toHtmlEscaped());
    const QString l_desc = m_myself->getField(M1Env::ORG_DESC_SIID);
    if(l_desc.length() > 0) l_html += QString("<p>%1</p>\n").arg(l_desc.toHtmlEscaped());

    QStringList l_rows;
    auto l_row = [&l_rows](const QString& p_name, const QString& p_html){
        if(p_html.length() > 0) l_rows.append(QString("<tr><td>%1</td><td>:</td><td>%2</td></tr>").arg(p_name, p_html));
    };
    QStringList l_alternates;
    for(M1Store::Item_lv2* l_alt : alternateNames(m_myself))
        l_alternates.append(getInterp(l_alt)->inTreeDisplayText(nullptr).toHtmlEscaped());
    l_row("Other names", l_alternates.join("<br/>"));
    for(const auto& l_field : QList<std::pair<M1Env::SpecialItemID, QString>>{
            {M1Env::ORG_ROLE_SIID, "Role"}, {M1Env::ORG_FOUNDED_SIID, "Founded"}, {M1Env::ORG_DISSOLVED_SIID, "Dissolved"},
            {M1Env::ORG_LOCATION_SIID, "Location"}, {M1Env::ORG_IDNO_SIID, "Identifier"}, {M1Env::ORG_NOTE_SIID, "Note"}})
        l_row(l_field.second, m_myself->getField(l_field.first).toHtmlEscaped());
    QStringList l_subs;
    for(M1Store::Item_lv2* l_sub : subOrgs(m_myself))
        l_subs.append(QString("<a href=\"%1item/%2\">%3</a>").arg(M1Env::INTERNAL_LINK_PREFIX).arg(l_sub->item_id())
                          .arg(getInterp(l_sub)->inTreeDisplayText(nullptr).toHtmlEscaped()));
    l_row("Sub-organizations", l_subs.join("<br/>"));
    if(!l_rows.isEmpty()) l_html += QString("<table>\n%1\n</table>\n").arg(l_rows.join("\n"));
    return l_html + contactsHtml();
}

/**
 * @brief Edit form: name, fields and Contact IDs
 */
QWidget* M1MidPlane::OrgInterp::get_edit_widget(){
    QWidget* l_panel_widget = new QWidget();
    m_form = l_panel_widget;
    QVBoxLayout* l_panel_layout = new QVBoxLayout(l_panel_widget);

    QWidget* l_button_bar = new QWidget(l_panel_widget);
    QHBoxLayout* l_bar_layout = new QHBoxLayout(l_button_bar);
    l_bar_layout->setContentsMargins(0, 0, 0, 0);
    QPushButton* l_save_btn = new QPushButton("Save", l_button_bar);
    l_bar_layout->addWidget(l_save_btn);
    l_bar_layout->addStretch(1);
    l_panel_layout->addWidget(l_button_bar);
    QObject::connect(l_save_btn, &QPushButton::clicked, this, &M1MidPlane::OrgInterp::save_org);

    QGroupBox* l_box = new QGroupBox("Organization", l_panel_widget);
    QFormLayout* l_form = new QFormLayout(l_box);
    m_line_edits.clear();
    m_text_edits.clear();
    m_label_edit = new QLineEdit(m_myself->text(), l_box);
    l_form->addRow("Name", m_label_edit);
    // third member: long text
    for(const auto& l_field : QList<std::tuple<M1Env::SpecialItemID, QString, bool>>{
            {M1Env::TEI_TYPE_ATTR_SIID, "Type", false},
            {M1Env::ORG_ROLE_SIID, "Role", false},
            {M1Env::ORG_DESC_SIID, "Description", true},
            {M1Env::ORG_FOUNDED_SIID, "Founded", false},
            {M1Env::ORG_DISSOLVED_SIID, "Dissolved", false},
            {M1Env::ORG_LOCATION_SIID, "Location", false},
            {M1Env::ORG_IDNO_SIID, "Identifier", false},
            {M1Env::ORG_NOTE_SIID, "Note", true},
            // language: alternate names only. Key: TEI @xml:id used to match the <name> references to this organization
            {M1Env::TEI_LANG_ATTR_SIID, "Language (alternate names)", false},
            {M1Env::TEI_NAME_TERM_KEY_SIID, "Key", false}}){
        const QString l_value = m_myself->getField(std::get<0>(l_field));
        if(std::get<2>(l_field)){
            QPlainTextEdit* l_edit = new QPlainTextEdit(l_value, l_box);
            l_edit->setMaximumHeight(120);
            l_form->addRow(std::get<1>(l_field), l_edit);
            m_text_edits.append({std::get<0>(l_field), l_edit});
        }
        else{
            QLineEdit* l_edit = new QLineEdit(l_value, l_box);
            if(std::get<0>(l_field) == M1Env::ORG_IDNO_SIID) l_edit->setPlaceholderText("value, or TYPE: value (e.g. ISNI: 0000 0001 2188 0914)");
            l_form->addRow(std::get<1>(l_field), l_edit);
            m_line_edits.append({std::get<0>(l_field), l_edit});
        }
    }
    l_panel_layout->addWidget(l_box);
    l_panel_layout->addWidget(contactsBox());
    l_panel_layout->addStretch(1);

    // the form may be bigger than the edit tab
    QScrollArea* l_scroll = new QScrollArea();
    l_scroll->setWidgetResizable(true);
    l_scroll->setWidget(l_panel_widget);
    return l_scroll;
}

/**
 * @brief Save button: name, fields and Contact IDs
 */
void M1MidPlane::OrgInterp::save_org(){
    if(m_form.isNull()) return;
    M1Store::Transaction l_archive_tx("Save organization");

    const QString l_label = m_label_edit->text().trimmed();
    if(l_label != m_myself->text()) m_myself->setText_lv1(l_label);
    for(const auto& l_edit : m_line_edits) setOrClearField(m_myself, l_edit.first, l_edit.second->text().trimmed());
    for(const auto& l_edit : m_text_edits) setOrClearField(m_myself, l_edit.first, l_edit.second->toPlainText().trimmed());

    saveContactRows();
    m_myself->updateSearchStringFromFields();
    if(m_tree_row != nullptr) m_tree_row->performPostUpdate();
}
