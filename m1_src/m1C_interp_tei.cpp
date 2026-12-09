#include "m1C_interp.h"
#include "m1C_tei_interface.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"

#include <QUrl>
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
 * @brief Plain text of a rendered HTML fragment, for the tree labels: tags removed, entities of the text escaped by the
 * TEI Interps (see TEI_Container::baseText()) decoded, white space collapsed
 * @param p_html the HTML fragment
 * @return the plain text
 */
static QString plainOfHtml(QString p_html){
    return p_html.replace(g_re_html_tags, "").replace(g_re_space, " ")
        .replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&#39;", "'").replace("&amp;", "&");
}

/**
 * @file m1C_interp_tei.cpp
 * @brief TEI-related subclasses of Interp: works, texts, TEI_Container and its descendants, lexicon folders and entries
 */

/** --------------------------------------------------------------- TextInterp ---------------------------------
 * @brief M1MidPlane::TextInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TextInterp* M1MidPlane::TextInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TextInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TextInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_SIID))
        l_ret = new TextInterp(p_myself);
    M1_FUNC_EXIT
        return l_ret;
}

/**
 * @brief M1MidPlane::TextInterp::TextInterp
 * @param p_myself
 */
M1MidPlane::TextInterp::TextInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself) {}

/**
 * @brief M1MidPlane::TextInterp::inTreeDisplayText
 * @return
 */
QString M1MidPlane::TextInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    QString l_author = authorText();
    return QString("%1%2").arg(l_author.length() > 0 ? QString("[%1] ").arg(l_author) : "").arg(titleWithSubtitle(m_myself));
}

/**
 * @brief Subtitle of a text or work: label of the first TXTST vertex it owns, otherwise its TXSBT field ("" if none)
 */
QString M1MidPlane::TextInterp::subtitleOf(const M1Store::Item_lv2* p_item){
    for(M1Store::Item_lv2_iterator l_it = p_item->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
           l_it.at()->getTarget_lv2()->isOfType(M1Env::SUBTITLE_SIID))
            return QString(l_it.at()->getTarget_lv2()->text());
    return p_item->getField(M1Env::TEXT_SUB_TITLE_SIID);
}

/**
 * @brief "Title — Subtitle" (just the title if there is no subtitle, see subtitleOf())
 */
QString M1MidPlane::TextInterp::titleWithSubtitle(const M1Store::Item_lv2* p_item){
    QString l_subtitle = subtitleOf(p_item).trimmed();
    return l_subtitle.isEmpty() ? QString(p_item->text()) : QString("%1 — %2").arg(p_item->text()).arg(l_subtitle);
}

/**
 * @brief Author name(s) of the text (", " separated)
 *
 * From the text's own Written by edges if any, otherwise from those of the work (WORKS) the text belongs to.
 * Names: see PersonInterp::shortName()
 *
 * @return the author name(s) ("" if none found)
 */
QString M1MidPlane::TextInterp::authorText() const{
    QString l_names = authorsOf(m_myself);
    if(l_names.isEmpty()){
        M1Store::Item_lv2* l_work_edge = m_myself->find_edge_generic(M1Env::BLNGS_SIID, M1Env::WORKS_SIID);
        if(l_work_edge != nullptr) l_names = authorsOf(l_work_edge->getTarget_lv2());
    }
    return l_names;
}

/**
 * @brief Names of the targets of the (live) Written by edges of a text or work (", " separated, see PersonInterp::shortName())
 *
 * @param p_item text or work node
 * @return the author name(s) ("" if none)
 */
QString M1MidPlane::TextInterp::authorsOf(const M1Store::Item_lv2* p_item){
    QStringList l_names;
    for(M1Store::Item_lv2_iterator l_it = p_item->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::TEXT_WRITTEN_BY_SIID)){
            QString l_name = PersonInterp::shortName(l_it.at()->getTarget_lv2());
            if(l_name.length() > 0) l_names.append(l_name);
        }
    return l_names.join(", ");
}

/** --------------------------------------------------------------- WorkInterp ---------------------------------
 * @brief WorkInterp for WORKS nodes
 */
M1MidPlane::WorkInterp* M1MidPlane::WorkInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a WorkInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::WorkInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::WORKS_SIID))
        l_ret = new WorkInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::WorkInterp::WorkInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief "[Author(s)] Title — Subtitle", like TextInterp::inTreeDisplayText()
 */
QString M1MidPlane::WorkInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    QString l_author = TextInterp::authorsOf(m_myself);
    return QString("%1%2").arg(l_author.length() > 0 ? QString("[%1] ").arg(l_author) : "").arg(TextInterp::titleWithSubtitle(m_myself));
}

/**
 * @brief M1MidPlane::TextInterp::getHtmlVirtual
 * @param p_edge
 * @return
 */
QString M1MidPlane::TextInterp::getHtmlVirtual(){
    initialize();
    QString l_html;
    // title
    l_html += QString("<h2>%1</h2>\n").arg(m_myself->text());

    // author
    QString l_author = authorText();
    if(l_author.length() > 0) l_html += QString("<h3>by: %1</h3>\n").arg(l_author.toHtmlEscaped());

    // alternate and subtitle
    QString l_alt_title = m_myself->getField(M1Env::TEXT_ALT_TITLE_SIID);
    QString l_sub_title = m_myself->getField(M1Env::TEXT_SUB_TITLE_SIID);
    if(l_alt_title.length() > 0) l_html += QString("<h2>Otherwise known as: %1</h2>\n").arg(l_alt_title);
    if(l_sub_title.length() > 0) l_html += QString("<h3>%1</h3>\n").arg(l_sub_title);

    QStringList l_para_strings;
    for(const auto& l_interp: m_para_list)
        l_para_strings.append(l_interp->baseText());

    return l_html + "<p>" + l_para_strings.join(" ") + "</p>";
}

void M1MidPlane::TextInterp::initialize(){
    if(!m_initialized){
        for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
            // deleted (EDGE_DEAD) edges are ignored
            if(!l_it.at()->isFullEdge() || l_it.at()->isDead()) continue;
            else if((l_it.at()->isOfType(M1Env::OWNS_SIID) && (l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_PARA_SIID) ||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_DIV_SIID))))
                m_para_list.push_back(getInterp(l_it.at()->getTarget_lv2()));
        m_initialized = true;
    }
}

/** --------------------------------------------------------------- TEI_Container ---------------------------------
 * @brief M1MidPlane::TEI_Container::initialize
 */
M1MidPlane::TEI_Container::TEI_Container(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

void M1MidPlane::TEI_Container::initialize(){
    if(!m_initialized){
        for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorAuto(); !l_it.beyondEnd(); l_it.next())
            // deleted (EDGE_DEAD) edges are ignored
            if(!l_it.at()->isFullEdge() || l_it.at()->isDead()) continue;
            // heading: only a <head> chunk *owned* by this container (not, e.g., the <head> a chunk belongs to,
            // reached through its BLNGS edge -- that made baseText() of a child-less chunk inside a <head>
            // recurse endlessly through its parent)
            else if(l_it.at()->isOfType(M1Env::OWNS_SIID) &&
                     l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_CHUNK_SIID) && l_it.at()->getTarget_lv2()->getField(M1Env::TEI_TAG_NAME_SIID) == "head")
                m_heading = getInterp(l_it.at()->getTarget_lv2());
            else if((l_it.at()->isOfType(M1Env::OWNS_SIID) && (l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_CHUNK_SIID) ||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_PARA_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_DIV_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_TABLE_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_ROW_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_CELL_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_FIGURE_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_QUOTE_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_EG_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_LIST_SIID)||
                                                                l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_ITEM_SIID)) ||
                      (l_it.at()->isOfType(M1Env::TEXT_HIGHLIGHT_QUOTE_SIID) && l_it.at()->getTarget_lv2()->isOfType(M1Env::TEXT_HIGHLIGHT_SIID))))
                m_descendant_list.push_back(getInterp(l_it.at()->getTarget_lv2()));
        m_initialized = true;
    }
}

QString M1MidPlane::TEI_Container::baseText(){
    initialize();
    if(m_descendant_list.empty()){
        if(m_heading != nullptr)
            return QString("<p style=\"text-align: center;\">%1</p>").arg(m_heading->baseText());
        else
            return QString(m_myself->text()).toHtmlEscaped();   // text of the source: "<", "&", ... are not markup
    }

    // chunks are joined using their own PCTLF (leading space) and PCTRT (trailing punctuation,
    // glued to this chunk from what follows it in the source) fields instead of a plain space,
    // so the original TEI spacing/punctuation is reproduced -- see TEIInterface::create_chunk()
    // and the Characters-run handling in loadTeiInternal()
    QString l_ret;
    bool l_first = true;
    for(const auto& l_cur_chunk: m_descendant_list){
        QString l_base_text = l_cur_chunk->baseText();
        // trimmed: a chunk's own rendered HTML (e.g. the indented <span> block built for
        // "note") may carry incidental leading/trailing whitespace that is not part of its
        // content; only PCTLF/PCTRT are allowed to introduce separators between chunks
        l_base_text = QString("%1").arg(l_base_text.replace(g_re_no_base, "")).trimmed();

        // first child: never a leading space (the importer does not set one) but possibly opening bracket(s)
        // glued to it in the source, e.g. "(<name>X</name>) ..." --> PCTLF = "("
        l_ret += (l_first ? l_cur_chunk->myself()->getField(M1Env::PCTLF_SIID).trimmed() : l_cur_chunk->myself()->getField(M1Env::PCTLF_SIID)).toHtmlEscaped();
        l_ret += l_base_text;
        l_ret += l_cur_chunk->myself()->getField(M1Env::PCTRT_SIID).toHtmlEscaped();
        l_first = false;
    }

    return l_ret;
}

/** --------------------------------------------------------------- TEI_DivInterp ---------------------------------
 * @brief M1MidPlane::TEI_DivInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_DivInterp* M1MidPlane::TEI_DivInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_DivInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_DivInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_DIV_SIID)){
        l_ret = new TEI_DivInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "<div>" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_DivInterp::TEI_DivInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}

QString M1MidPlane::TEI_DivInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    // <front>, <back>, <titlePage>, ... (see TEIInterface::divLikeTags()): their label already starts with the tag
    if(m_myself->getField(M1Env::TEI_TAG_NAME_SIID).length() > 0){
        const QString l_heading = plainOfHtml(TEI_Container::get_heading());
        return l_heading.trimmed().isEmpty() ? QString(m_myself->text()) :
                   QString("%1: %2").arg(m_myself->text()).arg(M1Store::StorageStatic::maxLengthChop(l_heading, 50));
    }
    return QString("<div> %1: %2")
        .arg(m_myself->text())
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::get_heading()), 50));
}
QString M1MidPlane::TEI_DivInterp::baseText(){
    // <front>, <back>, <titlePage>, <docTitle>, <epigraph> (see TEIInterface::divLikeTags()): no heading line unless they have a <head>
    const QString l_tag = m_myself->getField(M1Env::TEI_TAG_NAME_SIID);
    if(l_tag.length() > 0){
        const QString l_style = l_tag == "titlePage" ? QString(" style=\"text-align: center; margin: 1em 0 2.5em 0;\"") :
                                l_tag == "epigraph" ? QString(" style=\"margin: 0 0 1.5em 40%; font-style: italic;\"") :
                                (l_tag == "front" || l_tag == "back") ? QString(" style=\"margin-bottom: 2em;\"") : QString();
        const QString l_heading = TEI_Container::get_heading();
        return QString("<div%1>\n").arg(l_style) +
               (plainOfHtml(l_heading).trimmed().isEmpty() ? QString() : QString("<p style=\"font-weight: bold\">%1</p>\n").arg(l_heading)) +
               (descendants().empty() ? QString() : TEI_Container::baseText()) + "</div>\n";
    }
    // a <div> with only a heading (e.g. just created from the tree display): TEI_Container::baseText() would
    // fall back on the heading again (centered) --> nothing after the bold heading
    // conversation questions: light blue bar on the left (same shape as the grey bar of the occurrence paragraphs)
    const QString l_style = m_myself->getField(M1Env::TEI_TYPE_ATTR_SIID) == "question" ?
                                QString(" style=\"border-left: 3px solid #9cf; padding-left: 0.8em;\"") : QString();
    return QString("<div%1><p style=\"font-weight: bold\">%2</p>\n")
               .arg(l_style, TEI_Container::get_heading()) +
           (descendants().empty() ? QString() : TEI_Container::baseText()) + "</div>\n";
}

QString M1MidPlane::TEI_DivInterp::getHtmlVirtual(){
    return this->baseText();
}

/** --------------------------------------------------------------- TEI_ParagraphInterp ---------------------------------
 * @brief M1MidPlane::TEI_ParagraphInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_ParagraphInterp* M1MidPlane::TEI_ParagraphInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_ParagraphInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_ParagraphInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_PARA_SIID)){
        l_ret = new TEI_ParagraphInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "<p>" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_ParagraphInterp::TEI_ParagraphInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}

QString M1MidPlane::TEI_ParagraphInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("%1: %2")
        .arg(m_myself->text())
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::baseText()), 50));
}
QString M1MidPlane::TEI_ParagraphInterp::baseText(){
    return "<p>" + TEI_Container::baseText() + "</p>\n";
}

QString M1MidPlane::TEI_ParagraphInterp::getHtmlVirtual(){
    return this->baseText();
}

/** --------------------------------------------------------------- TEI_ChunkInterp ---------------------------------
 * @brief M1MidPlane::TEI_ChunkInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_ChunkInterp* M1MidPlane::TEI_ChunkInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_ChunkInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_ChunkInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_CHUNK_SIID)){
        l_ret = new TEI_ChunkInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "chunk" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_ChunkInterp::TEI_ChunkInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){
    m_chunk_tag = m_myself->getField(M1Store::TEI_TAG_NAME_SIID);
}

QString M1MidPlane::TEI_ChunkInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    QString l_base_text = M1Store::StorageStatic::maxLengthChop(plainOfHtml(baseText()), 50);
    QString l_ret;

    if(m_chunk_tag == "name") l_ret = QString("<name> %1").arg(l_base_text);
    else if(m_chunk_tag == "head") l_ret = QString("<head> %1").arg(l_base_text);
    else if(m_chunk_tag == "hi") l_ret = QString("<hi> %1").arg(l_base_text);
    else if(m_chunk_tag == "term") l_ret = QString("<term> %1").arg(l_base_text);
    else if(m_chunk_tag == "title") l_ret = QString("<title> %1").arg(l_base_text);
    else if(m_chunk_tag == "q") l_ret = QString("<q> %1").arg(l_base_text);
    else if(m_chunk_tag == "cit" || m_chunk_tag == "bibl" || m_chunk_tag == "author" || m_chunk_tag == "publisher" ||
             m_chunk_tag == "date" || m_chunk_tag == "pubPlace" || m_chunk_tag == "citedRange" ||
             m_chunk_tag == "biblScope" || m_chunk_tag == "ref" ||
             m_chunk_tag == "foreign" || m_chunk_tag == "span" || m_chunk_tag == "formula" || m_chunk_tag == "code")
        l_ret = QString("<%1> %2").arg(m_chunk_tag).arg(l_base_text);
    else if(m_chunk_tag == "note") l_ret = QString("<note> %1").arg(l_base_text);
    else if(m_chunk_tag == "lg") l_ret = QString("<lg> %1").arg(l_base_text);
    else if(m_chunk_tag == "l") l_ret = QString("<l> %1").arg(l_base_text);
    else if(TEIInterface::titlePageTags().contains(m_chunk_tag)) l_ret = QString("<%1> %2").arg(m_chunk_tag, l_base_text);
    else l_ret = l_base_text;

    return l_ret.replace(g_re_space, " ");
}
QString M1MidPlane::TEI_ChunkInterp::getHtmlVirtual(){
    return baseText();
}

QSet<M1Env::ItemID> M1MidPlane::TEI_ChunkInterp::cm_highlighted;

/**
 * @brief The lexicon entry a <name>/<term> chunk is an occurrence of: target of its first live OCCLY edge
 * @param p_chunk the chunk
 * @return the entry, nullptr if none
 */
M1Store::Item_lv2* M1MidPlane::TEI_ChunkInterp::lexiconEntryOf(const M1Store::Item_lv2* p_chunk){
    for(M1Store::Item_lv2_iterator l_it = p_chunk->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::LEXICON_OOCUR_UP_SIID))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

QString M1MidPlane::TEI_ChunkInterp::baseText(){
    // occurrence highlighted on a lexicon entry's page: white on a dark background, instead of the usual <name>/<term> colors
    if(cm_highlighted.contains(m_myself->item_id())){
        QString l_inner;
        if(m_chunk_tag == "name" || m_chunk_tag == "term") l_inner = TEI_Container::baseText();
        else{
            cm_highlighted.remove(m_myself->item_id());
            l_inner = baseText();
            cm_highlighted.insert(m_myself->item_id());
        }
        // names: dark pink, terms: dark purple; an <author> (bibliography) is the occurrence of a person --> as a <name>
        const char* l_bg = (m_chunk_tag == "name" || m_chunk_tag == "author") ? "#a3195b" : m_chunk_tag == "term" ? "#4b1f7a" : "#335";
        return QString("<span style=\"color: white; background-color: %1;\">%2</span>").arg(l_bg).arg(l_inner);
    }
    if(m_chunk_tag == "Characters") return QString(m_myself->text()).toHtmlEscaped();
    // <name>/<term>/<title> are containers: their text is in their sub-chunks (their own label is
    // "[tag] joined text"). TEI_Container::baseText() falls back on the label when there are no
    // sub-chunks, which keeps texts imported before they became containers displaying correctly
    // <name>/<term> with a lexicon entry: link to it (opens the entry, see MainWindow::internalLinkClicked())
    if(m_chunk_tag == "name" || m_chunk_tag == "term"){
        const QString l_span = QString("<span style=\"background-color: %1;\">%2</span>")
                                   .arg(m_chunk_tag == "name" ? "#fdd" : "#ddf").arg(TEI_Container::baseText());
        const M1Store::Item_lv2* l_entry = lexiconEntryOf(m_myself);
        if(l_entry == nullptr) return l_span;
        return QString("<a href=\"%1item/%2\" title=\"%3\" style=\"color: inherit; text-decoration: none;\">%4</a>")
            .arg(M1Env::INTERNAL_LINK_PREFIX).arg(l_entry->item_id()).arg(QString(l_entry->text()).toHtmlEscaped(), l_span);
    }
    if(m_chunk_tag == "title") return QString("<i>%1</i>").arg(TEI_Container::baseText());
    // <q>: the quotation marks are not in the source text --> added here
    if(m_chunk_tag == "q"){
        QString l_quoted = QString("“%1”").arg(TEI_Container::baseText());
        QString l_rend = m_myself->getField(M1Env::TEI_REND_ATTR_SIID);
        if(l_rend == "italic") return QString("<i>%1</i>").arg(l_quoted);
        if(l_rend == "bold") return QString("<b>%1</b>").arg(l_quoted);
        if(l_rend == "underline") return QString("<u>%1</u>").arg(l_quoted);
        return l_quoted;
    }
    // <cit>: block made of the <quote> (rendered as an indented paragraph) followed by its <bibl>
    // The children are joined as in TEI_Container::baseText() except that the <quote> paragraph gets no bottom margin
    // and the <bibl> is put in a block indented like the <quote>, so that it sits right under it with no vertical gap
    if(m_chunk_tag == "cit"){
        if(descendants().empty()) return QString("<div style=\"margin-bottom: 1em;\">\n%1</div>\n").arg(TEI_Container::baseText());
        QString l_ret;
        bool l_first = true;
        for(const auto& l_cur_chunk: descendants()){
            QString l_base_text;
            if(auto l_quote = std::dynamic_pointer_cast<TEI_QuoteInterp>(l_cur_chunk))
                l_base_text = l_quote->baseTextStyled(" margin-bottom: 0;");
            else
                l_base_text = l_cur_chunk->baseText();
            l_base_text = QString("%1").arg(l_base_text.replace(g_re_no_base, "")).trimmed();
            if(l_cur_chunk->myself()->getField(M1Store::TEI_TAG_NAME_SIID) == "bibl")
                l_base_text = QString("<div style=\"padding-left: 2em; margin-top: 0;\">%1</div>").arg(l_base_text);

            if(!l_first) l_ret += l_cur_chunk->myself()->getField(M1Env::PCTLF_SIID).toHtmlEscaped();
            l_ret += l_base_text;
            l_ret += l_cur_chunk->myself()->getField(M1Env::PCTRT_SIID).toHtmlEscaped();
            l_first = false;
        }
        return QString("<div style=\"margin-bottom: 1em;\">\n%1</div>\n").arg(l_ret);
    }
    // <ref target="...">: link. <bibl> and the other bibliographic components (<author>, <date>, <publisher>,
    // <pubPlace>, <citedRange>, <biblScope>) are rendered as plain text by the final else below
    // (TEI_Container::baseText() returns the label of a child-less chunk)
    if(m_chunk_tag == "ref"){
        QString l_target = m_myself->getField(M1Env::TEI_TARGET_ATTR_SIID);
        return l_target.length() > 0 ? QString("<a href=\"%1\">%2</a>").arg(l_target.toHtmlEscaped()).arg(QString(m_myself->text()).toHtmlEscaped()) : QString(m_myself->text()).toHtmlEscaped();
    }
    // <foreign>, <span>, <formula>, <code>: as <hi> if they have a @rend, otherwise their own default rendering
    if(m_chunk_tag == "foreign" || m_chunk_tag == "span" || m_chunk_tag == "formula" || m_chunk_tag == "code"){
        QString l_rend = m_myself->getField(M1Env::TEI_REND_ATTR_SIID);
        if(l_rend.length() == 0){
            if(m_chunk_tag == "foreign") return QString("<i>%1</i>").arg(TEI_Container::baseText());
            if(m_chunk_tag == "formula") return QString("<span style=\"font-family: serif; font-style: italic;\">%1</span>").arg(TEI_Container::baseText());
            if(m_chunk_tag == "code") return QString("<code>%1</code>").arg(TEI_Container::baseText());
            return TEI_Container::baseText();
        }
    }
    // <hi>: italic unless @rend says otherwise ("normal" = no particular rendering)
    if(m_chunk_tag == "hi" || m_chunk_tag == "foreign" || m_chunk_tag == "span" || m_chunk_tag == "formula" || m_chunk_tag == "code"){
        QString l_rend = m_myself->getField(M1Env::TEI_REND_ATTR_SIID);
        if(l_rend == "normal") return TEI_Container::baseText();
        if(l_rend == "sup" || l_rend == "sub") return QString("<%1>%2</%1>").arg(l_rend).arg(TEI_Container::baseText());
        return QString("<%1>%2</%1>").arg(l_rend == "bold" ? "b" : l_rend == "underline" ? "u" : "i").arg(TEI_Container::baseText());
    }
    if(m_chunk_tag == "note"){
        QString l_note_n = m_myself->getField(M1Store::TEI_N_ATTR_SIID);
        return \
            QString("    <span class=\"footnote-container\">\n") + \
            QString("        <button class=\"footnote-btn\" aria-expanded=\"false\" aria-controls=\"fn%1-content\">[%1]</button>\n").arg(l_note_n) + \
            QString("        <span class=\"footnote-popup\" id=\"fn%1-content\" role=\"tooltip\">\n%2\n").arg(l_note_n).arg(TEI_Container::baseText()) + \
            QString("        </span>\n") + \
            QString("    </span>\n");
    }
    if(m_chunk_tag == "l") return TEI_Container::baseText() + "<br/>\n";
    // title page lines: centered blocks; <titlePart> main (or untyped) / sub / other (super, desc, ...) in decreasing sizes
    if(TEIInterface::titlePageTags().contains(m_chunk_tag)){
        QString l_style = "text-align: center; margin: 0.4em 0;";
        if(m_chunk_tag == "titlePart"){
            const QString l_type = m_myself->getField(M1Env::TEI_TYPE_ATTR_SIID);
            if(l_type.isEmpty() || l_type == "main") l_style += " font-size: 1.8em; font-weight: bold;";
            else if(l_type == "sub") l_style += " font-size: 1.3em; font-weight: bold;";
            else l_style += " font-size: 1.1em; font-variant: small-caps; letter-spacing: 0.05em;";
        }
        else if(m_chunk_tag == "docAuthor") l_style += " font-size: 1.2em;";
        else if(m_chunk_tag == "byline") l_style += " margin-top: 1.2em;";
        return QString("<div style=\"%1\">%2</div>\n").arg(l_style, TEI_Container::baseText());
    }
    if(m_chunk_tag == "lg") return QString("<div style=\"padding-left: 2em; font-style: italic; margin-bottom: 1em;\">\n%1</div>\n").arg(TEI_Container::baseText());
    else return TEI_Container::baseText();
}

/** --------------------------------------------------------------- TEI_TableInterp ---------------------------------
 * @brief M1MidPlane::TEI_TableInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_TableInterp* M1MidPlane::TEI_TableInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_TableInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_TableInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_TABLE_SIID)){
        l_ret = new TEI_TableInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "chunk" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_TableInterp::TEI_TableInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_TableInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("%1: %2")
        .arg(m_myself->text())
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::get_heading()), 50));
}
QString M1MidPlane::TEI_TableInterp::baseText(){
    return "<table style=\"border-collapse: collapse;\">\n" + TEI_Container::baseText() + "</table>\n";
}
QString M1MidPlane::TEI_TableInterp::getHtmlVirtual(){
    return this->baseText();
}

/** --------------------------------------------------------------- TEI_RowInterp ---------------------------------
 * @brief M1MidPlane::TEI_RowInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_RowInterp* M1MidPlane::TEI_RowInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_RowInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_RowInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_ROW_SIID)){
        l_ret = new TEI_RowInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "chunk" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_RowInterp::TEI_RowInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_RowInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("%1: %2")
        .arg(m_myself->text())
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(this->baseText()), 50));
}
QString M1MidPlane::TEI_RowInterp::getHtmlVirtual(){
    qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_RowInterp getHtmlVirtual()" << this->baseText();
    return QString("<table style=\"border-collapse: collapse;\">%1</table>").arg(this->baseText());
}
QString M1MidPlane::TEI_RowInterp::baseText(){
    qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_RowInterp baseText()" << TEI_Container::baseText();
    return "<tr>\n" + TEI_Container::baseText() + "</tr>\n";
}

/** --------------------------------------------------------------- TEI_CellInterp ---------------------------------
 * @brief M1MidPlane::TEI_CellInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_CellInterp* M1MidPlane::TEI_CellInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_CellInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_CellInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_CELL_SIID)){
        l_ret = new TEI_CellInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "chunk" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_CellInterp::TEI_CellInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_CellInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("%1: %2")
        .arg(m_myself->text())
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(baseText()), 50));
}
QString M1MidPlane::TEI_CellInterp::getHtmlVirtual(){
    return QString("<table><tr>%1</tr></table>").arg(this->baseText());
}
QString M1MidPlane::TEI_CellInterp::baseText(){
    return "<td style=\"border: 1px solid black; padding: .3em\">\n" + TEI_Container::baseText() + "</td>\n";
}

/** --------------------------------------------------------------- TEI_FigureInterp ---------------------------------
 * @brief M1MidPlane::TEI_FigureInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_FigureInterp* M1MidPlane::TEI_FigureInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_FigureInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_FigureInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_FIGURE_SIID)){
        l_ret = new TEI_FigureInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_FigureInterp" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_FigureInterp::TEI_FigureInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_FigureInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("<figure> %1")
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::get_heading()), 50));
}
QString M1MidPlane::TEI_FigureInterp::getHtmlVirtual(){return this->baseText();}
QString M1MidPlane::TEI_FigureInterp::baseText(){
    return QString("<p style=\"padding-left:2em;\">\n<img src=\"%1\" style=\"display: block; margin: 0 auto; max-width: 90%; height: auto;\"/>\n%2</p>\n")
        .arg(QUrl::fromPercentEncoding(m_myself->getField(M1Env::TEI_GRAPHIC_SIID).toUtf8()))
        .arg(TEI_Container::baseText());
}

/** --------------------------------------------------------------- TEI_QuoteInterp ---------------------------------
 * @brief M1MidPlane::TEI_QuoteInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_QuoteInterp* M1MidPlane::TEI_QuoteInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_QuoteInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_QuoteInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_QUOTE_SIID)){
        l_ret = new TEI_QuoteInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_QuoteInterp" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_QuoteInterp::TEI_QuoteInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_QuoteInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("<quote> %1")
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::baseText()), 50));
}
QString M1MidPlane::TEI_QuoteInterp::getHtmlVirtual(){
    return this->baseText();
}
QString M1MidPlane::TEI_QuoteInterp::baseText(){
    return baseTextStyled("");
}
/// same as baseText() with extra CSS appended to the <p> style (used by <cit> to remove the bottom margin)
QString M1MidPlane::TEI_QuoteInterp::baseTextStyled(const QString& p_extra_style){
    return "<p style=\"padding-left: 2em; font-style: italic;" + p_extra_style + "\">" + TEI_Container::baseText() + "</p>\n";
}

/** --------------------------------------------------------------- TEI_EgInterp ---------------------------------
 * @brief <eg xml:space="preserve">: as a paragraph-level <quote> (indented block), upright, line breaks kept
 */
M1MidPlane::TEI_EgInterp* M1MidPlane::TEI_EgInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_EgInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_EgInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_EG_SIID)) l_ret = new TEI_EgInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_EgInterp::TEI_EgInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_EgInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("<eg> %1")
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::baseText()), 50));
}
QString M1MidPlane::TEI_EgInterp::getHtmlVirtual(){
    return this->baseText();
}
QString M1MidPlane::TEI_EgInterp::baseText(){
    // preformatted (code, ...): fixed-width font, line breaks and indentation kept
    return "<p style=\"padding-left: 2em; white-space: pre-wrap; font-family: monospace;\">" + TEI_Container::baseText() + "</p>\n";
}

/** --------------------------------------------------------------- TEI_ListInterp ---------------------------------
 * @brief M1MidPlane::TEI_ListInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_ListInterp* M1MidPlane::TEI_ListInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_ListInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_ListInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_LIST_SIID)){
        l_ret = new TEI_ListInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_ListInterp" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_ListInterp::TEI_ListInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}

QString M1MidPlane::TEI_ListInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("<list type=%1> %2")
        .arg(m_myself->getField(M1Env::TEI_LIST_TYPE_SIID))
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::baseText()), 50));
}
QString M1MidPlane::TEI_ListInterp::getHtmlVirtual(){
    return this->baseText();
}
QString M1MidPlane::TEI_ListInterp::baseText(){
    return "<ul>\n" + TEI_Container::baseText() + "</ul>\n";
}

/** --------------------------------------------------------------- TEI_ItemInterp ---------------------------------
 * @brief M1MidPlane::TEI_ItemInterp::getOneIfMatch
 * @param p_myself
 * @return
 */
M1MidPlane::TEI_ItemInterp* M1MidPlane::TEI_ItemInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a TEI_ItemInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::TEI_ItemInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::TEXT_ITEM_SIID)){
        l_ret = new TEI_ItemInterp(p_myself);
        qCDebug(g_cat_tmp_spotlight).noquote() << "TEI_ListInterp" << p_myself->dbgShort();
    }
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::TEI_ItemInterp::TEI_ItemInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::TEI_Container::TEI_Container(p_myself){}
QString M1MidPlane::TEI_ItemInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    return QString("<item> %1")
        .arg(M1Store::StorageStatic::maxLengthChop(plainOfHtml(TEI_Container::baseText()), 50));
}
QString M1MidPlane::TEI_ItemInterp::getHtmlVirtual(){
    return this->baseText();
}
QString M1MidPlane::TEI_ItemInterp::baseText(){
    return "<li>\n" + TEI_Container::baseText() + "</li>\n";
}

/// helper: set a simple edge field or remove it if the new value is empty (same as in m1C_interp_generic.cpp)
static void setOrClearField(M1Store::Item_lv2* p_item, const M1Env::SpecialItemID p_field_type, const QString& p_value){
    M1Store::Item_lv2* l_field_edge = p_item->getFieldEdge(p_field_type);
    if(p_value.length() == 0){
        if(l_field_edge != nullptr) l_field_edge->unlinkEdge();
    }
    else if(l_field_edge == nullptr || l_field_edge->text() != p_value)
        p_item->setFieldEdge(p_value, p_field_type);
}

/** --------------------------------------------------------------- LexiconEntryInterp ---------------------------------
 * @brief LexiconEntryInterp::getOneIfMatch: full vertices of type LEXEY
 */
M1MidPlane::LexiconEntryInterp* M1MidPlane::LexiconEntryInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a LexiconEntryInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::LexiconEntryInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::LEXICON_ENTRY_SIID))
        l_ret = new LexiconEntryInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::LexiconEntryInterp::LexiconEntryInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief live OWNS edges from this entry to its senses (LXSNS), in edge order
 */
QList<M1Store::Item_lv2*> M1MidPlane::LexiconEntryInterp::senseEdges() const{
    QList<M1Store::Item_lv2*> l_ret;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
            l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_SENSE_SIID))
            l_ret.append(l_it.at());
    return l_ret;
}

/// links of the lexicon pages: same dark red as the tree's current (AUTO edge) row background, underlined on hover only
static const QString g_lexicon_link_css(
    "<style>a {color: #800000; text-decoration: none;} a:hover {text-decoration: underline;}</style>\n");

/**
 * @brief dictionary-like display: headword (label without its "[category]" prefix), category, language, key, numbered senses
 * and number of occurrences
 */
QString M1MidPlane::LexiconEntryInterp::getHtmlVirtual(){
    QString l_label = QString(m_myself->text());
    QString l_category;
    QString l_headword = l_label;
    static const QRegularExpression ls_re_prefix(R"(^\s*\[([^\]]*)\]\s*)");
    QRegularExpressionMatch l_m = ls_re_prefix.match(l_label);
    if(l_m.hasMatch()){
        l_category = l_m.captured(1);
        l_headword = l_label.mid(l_m.capturedEnd());
    }
    QString l_lang = m_myself->getField(M1Env::TEI_LANG_ATTR_SIID);
    QString l_key = m_myself->getField(M1Env::TEI_NAME_TERM_KEY_SIID);

    int l_occur_count = 0;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::LEXICON_OOCUR_DOWN_SIID)) l_occur_count++;

    QString l_html = g_lexicon_link_css + QString("<div style=\"font-family: serif;\">\n<p style=\"margin-bottom: 0.3em;\">"
                             "<span style=\"font-size: x-large; font-weight: bold;\">%1</span>").arg(l_headword.toHtmlEscaped());
    if(l_category.length() > 0) l_html += QString(" <span style=\"font-style: italic; color: #555;\">%1</span>").arg(l_category.toHtmlEscaped());
    if(l_lang.length() > 0) l_html += QString(" <span style=\"color: #555;\">[%1]</span>").arg(l_lang.toHtmlEscaped());
    l_html += "</p>\n";

    QList<M1Store::Item_lv2*> l_senses = senseEdges();
    if(l_senses.isEmpty())
        l_html += "<p style=\"font-style: italic; color: #888;\">(no definition)</p>\n";
    else{
        l_html += "<table style=\"margin-left: 1em;\">\n";
        for(M1Store::Item_lv2* l_edge : l_senses){
            M1Store::Item_lv2* l_sense = l_edge->getTarget_lv2();
            l_html += QString("<tr><td style=\"vertical-align: top; font-weight: bold; padding-right: 0.5em;\">%1%2</td><td style=\"padding-bottom: 0.4em;\">%3</td></tr>\n")
                          .arg(l_sense->getField(M1Env::TEI_N_ATTR_SIID).toHtmlEscaped())
                          .arg(l_senses.size() > 1 || l_sense->getField(M1Env::TEI_N_ATTR_SIID).length() > 0 ? "." : "")
                          .arg(QString(l_sense->text()).toHtmlEscaped());
        }
        l_html += "</table>\n";
    }

    l_html += QString("<p style=\"font-size: small; color: #777;\">%1%2 occurrence%3</p>\n</div>\n")
                  .arg(l_key.length() > 0 ? QString("Key: %1 — ").arg(l_key.toHtmlEscaped()) : QString())
                  .arg(l_occur_count).arg(l_occur_count == 1 ? "" : "s");
    m_occurrence_paragraphs = occurrenceParagraphs();
    if(l_occur_count > 0) l_html += "<h3>Occurrences</h3>\n" + occurrencesHtml(0);
    return l_html;
}

/// TEI parent of a node: origin of the live OWNS edge leading to it (= target of its BLNGS reciprocal); nullptr if none.
/// Searched from the top of the ring: BLNGS (ascending) edges sit above the AUTO edge, while starting from AUTO would
/// first go through all the OWNS edges of a container (very slow for a <div>)
static M1Store::Item_lv2* teiParentOf(M1Store::Item_lv2* p_node){
    for(M1Store::Item_lv2_iterator l_it = p_node->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::BLNGS_SIID) && l_it.at()->hasReciprocal() &&
            l_it.at()->getReciprocalEdge_lv2()->isOfType(M1Env::OWNS_SIID))
            return l_it.at()->getTarget_lv2();
    return nullptr;
}

/**
 * @brief the paragraphs holding this entry's occurrences (OCCLX edges, in edge order), one item per paragraph
 * (several occurrences in the same paragraph are grouped). An occurrence outside any <p> (heading, table cell, list item, ...)
 * uses its closest non-chunk container instead
 */
QList<M1MidPlane::LexiconEntryInterp::OccurrenceParagraph> M1MidPlane::LexiconEntryInterp::occurrenceParagraphs() const{
    QList<OccurrenceParagraph> l_ret;
    QHash<M1Env::ItemID, int> l_index;   // paragraph ID --> position in l_ret
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next()){
        if(!l_it.at()->isFullEdge() || l_it.at()->isDead() || !l_it.at()->isOfType(M1Env::LEXICON_OOCUR_DOWN_SIID)) continue;
        M1Store::Item_lv2* l_chunk = l_it.at()->getTarget_lv2();

        // walk up: first non-chunk container (fallback), first <p>, first <div>
        M1Store::Item_lv2* l_container = nullptr;
        M1Store::Item_lv2* l_para = nullptr;
        M1Store::Item_lv2* l_div = nullptr;
        M1Store::Item_lv2* l_text = nullptr;
        QSet<M1Env::ItemID> l_seen;
        for(M1Store::Item_lv2* l_cur = teiParentOf(l_chunk); l_cur != nullptr && !l_seen.contains(l_cur->item_id()); l_cur = teiParentOf(l_cur)){
            l_seen.insert(l_cur->item_id());
            if(l_cur->isOfType(M1Env::TEXT_SIID)){l_text = l_cur; break;}
            if(l_container == nullptr && !l_cur->isOfType(M1Env::TEXT_CHUNK_SIID)) l_container = l_cur;
            if(l_para == nullptr && l_cur->isOfType(M1Env::TEXT_PARA_SIID)) l_para = l_cur;
            if(l_div == nullptr && l_cur->isOfType(M1Env::TEXT_DIV_SIID)) l_div = l_cur;
        }
        M1Store::Item_lv2* l_shown = l_para != nullptr ? l_para : l_container;
        // directly in a <div> (e.g. its <head>), or a <p>-less container that is itself a <div>
        if(l_shown == nullptr || l_shown->isOfType(M1Env::TEXT_DIV_SIID)) l_shown = teiParentOf(l_chunk);
        if(l_shown == nullptr) continue;

        auto l_found = l_index.constFind(l_shown->item_id());
        if(l_found != l_index.constEnd()) l_ret[*l_found].m_chunks.insert(l_chunk->item_id());
        else{
            l_index.insert(l_shown->item_id(), l_ret.size());
            OccurrenceParagraph l_op;
            l_op.m_paragraph = l_shown;
            l_op.m_div = l_div;
            l_op.m_text = l_text;
            l_op.m_chunks.insert(l_chunk->item_id());
            l_ret.append(l_op);
        }
    }
    return l_ret;
}

/**
 * @brief HTML of occurrence paragraphs p_start to p_start + OCCURRENCE_PAGE - 1, each rendered as on its own page with the
 * occurrence(s) highlighted, followed by "Go to paragraph" / "Go to enclosing div" links; then, if more remain, a
 * "Next 10 occurrences" link (element id m1-more-occ) that is replaced with the next page (see internalLink())
 */
QString M1MidPlane::LexiconEntryInterp::occurrencesHtml(int p_start){
    // computed by getHtmlVirtual() (the page these occurrences are appended to)
    if(m_occurrence_paragraphs.isEmpty()) m_occurrence_paragraphs = occurrenceParagraphs();
    const QList<OccurrenceParagraph>& l_paragraphs = m_occurrence_paragraphs;
    const QString l_link_style("font-size: small; margin-right: 1.5em;");
    QString l_html;
    for(int i = p_start; i < l_paragraphs.size() && i < p_start + OCCURRENCE_PAGE; i++){
        const OccurrenceParagraph& l_op = l_paragraphs[i];
        TEI_ChunkInterp::cm_highlighted = l_op.m_chunks;
        QString l_para_html = getInterp(l_op.m_paragraph)->baseText();
        TEI_ChunkInterp::cm_highlighted.clear();

        l_html += QString("<div style=\"border-left: 3px solid #bbb; padding-left: 0.8em; margin-bottom: 1.2em;\">\n%1\n"
                          "<p style=\"margin-top: 0.2em;\"><a style=\"%2\" href=\"%3item/%4\">Go to paragraph</a>")
                      .arg(l_para_html).arg(l_link_style).arg(M1Env::INTERNAL_LINK_PREFIX).arg(l_op.m_paragraph->item_id());
        if(l_op.m_div != nullptr)
            l_html += QString("<a style=\"%1\" href=\"%2item/%3\">Go to enclosing div</a>")
                          .arg(l_link_style).arg(M1Env::INTERNAL_LINK_PREFIX).arg(l_op.m_div->item_id());
        if(l_op.m_text != nullptr)
            l_html += QString("<span style=\"font-size: small; color: #777;\">%1</span>").arg(QString(l_op.m_text->text()).toHtmlEscaped());
        l_html += "</p>\n</div>\n";
    }
    const int l_next = p_start + OCCURRENCE_PAGE;
    if(l_next < l_paragraphs.size())
        l_html += QString("<p id=\"m1-more-occ\"><a href=\"%1occurrences/%2/%3\">Next %4 occurrences</a> "
                          "<span style=\"font-size: small; color: #777;\">(%5 more)</span></p>\n")
                      .arg(M1Env::INTERNAL_LINK_PREFIX).arg(m_myself->item_id()).arg(l_next)
                      .arg(std::min<qsizetype>(OCCURRENCE_PAGE, l_paragraphs.size() - l_next))
                      .arg(l_paragraphs.size() - l_next);
    return l_html;
}

/**
 * @brief "Next 10 occurrences" link (https://m1.invalid/occurrences/<entry ItemID>/<start>): the next occurrence
 * paragraphs replace the link (element m1-more-occ), in place
 * @param p_action "occurrences" (anything else is not handled)
 * @param p_args [start]
 * @param p_element_id receives "m1-more-occ"
 * @param p_html receives the occurrence paragraphs (see occurrencesHtml())
 * @return true if handled
 */
bool M1MidPlane::LexiconEntryInterp::internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html){
    if(p_action != "occurrences" || p_args.size() != 1) return false;
    bool l_ok = false;
    const int l_start = p_args[0].toInt(&l_ok);
    if(!l_ok) return false;
    p_element_id = "m1-more-occ";
    p_html = occurrencesHtml(l_start);
    return true;
}

/**
 * @brief Edit form: label and senses in separate text areas (sense @n not editable), sense deletion and addition (at the bottom)
 */
QWidget *M1MidPlane::LexiconEntryInterp::get_edit_widget(){
    qCDebug(g_cat_interp_base).noquote() << QString("LexiconEntryInterp get_edit_widget()") << m_myself->dbgShort();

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
    l_bar_layout->addStretch(1);
    l_panel_layout->addWidget(l_button_bar);
    QObject::connect(l_save_btn, &QPushButton::clicked, this, &M1MidPlane::LexiconEntryInterp::save_entry);

    // label
    QGroupBox* l_label_box = new QGroupBox("Label", l_panel_widget);
    QVBoxLayout* l_label_layout = new QVBoxLayout();
    l_label_box->setLayout(l_label_layout);
    m_label_edit = new QPlainTextEdit(m_myself->text(), l_label_box);
    m_label_edit->setFixedHeight(m_label_edit->fontMetrics().lineSpacing() * 3 + 12);
    l_label_layout->addWidget(m_label_edit);
    l_panel_layout->addWidget(l_label_box);

    // senses
    QGroupBox* l_senses_box = new QGroupBox("Senses", l_panel_widget);
    QVBoxLayout* l_senses_box_layout = new QVBoxLayout();
    l_senses_box->setLayout(l_senses_box_layout);

    QWidget* l_senses_widget = new QWidget(l_senses_box);
    m_senses_layout = new QVBoxLayout();
    m_senses_layout->setContentsMargins(0, 0, 0, 0);
    l_senses_widget->setLayout(m_senses_layout);
    l_senses_box_layout->addWidget(l_senses_widget);

    QWidget* l_add_bar = new QWidget(l_senses_box);
    QHBoxLayout* l_add_layout = new QHBoxLayout();
    l_add_layout->setContentsMargins(0, 0, 0, 0);
    l_add_bar->setLayout(l_add_layout);
    QPushButton* l_add_btn = new QPushButton("Add Sense", l_add_bar);
    l_add_layout->addWidget(l_add_btn);
    l_add_layout->addStretch(1);
    l_senses_box_layout->addWidget(l_add_bar);
    QObject::connect(l_add_btn, &QPushButton::clicked, this, &M1MidPlane::LexiconEntryInterp::add_sense);

    l_panel_layout->addWidget(l_senses_box);
    l_panel_layout->addStretch(1);

    populateSenses();

    // the form may be bigger than the edit tab
    QScrollArea* l_scroll = new QScrollArea();
    l_scroll->setWidgetResizable(true);
    l_scroll->setWidget(l_panel_widget);
    return l_scroll;
}

/**
 * @brief (re)build the sense rows of the edit form from the graph
 */
void M1MidPlane::LexiconEntryInterp::populateSenses(){
    if(m_form.isNull() || m_senses_layout == nullptr) return;

    // remove existing rows (deleteLater bc this may be called from a slot triggered by one of their buttons)
    while(QLayoutItem* l_item = m_senses_layout->takeAt(0)){
        if(l_item->widget() != nullptr) l_item->widget()->deleteLater();
        delete l_item;
    }
    m_sense_rows.clear();

    for(M1Store::Item_lv2* l_edge : senseEdges()){
        SenseRow l_row;
        l_row.m_edge = l_edge;
        l_row.m_sense = l_edge->getTarget_lv2();

        QWidget* l_row_widget = new QWidget();
        QHBoxLayout* l_row_layout = new QHBoxLayout();
        l_row_layout->setContentsMargins(0, 0, 0, 0);
        l_row_widget->setLayout(l_row_layout);

        // @n: not editable
        QLabel* l_n_label = new QLabel(l_row.m_sense->getField(M1Env::TEI_N_ATTR_SIID), l_row_widget);
        l_n_label->setMinimumWidth(25);
        l_n_label->setAlignment(Qt::AlignRight | Qt::AlignTop);
        QFont l_bold = l_n_label->font();
        l_bold.setBold(true);
        l_n_label->setFont(l_bold);
        l_row_layout->addWidget(l_n_label, 0, Qt::AlignTop);

        l_row.m_text = new QPlainTextEdit(l_row.m_sense->text(), l_row_widget);
        l_row.m_text->setFixedHeight(l_row.m_text->fontMetrics().lineSpacing() * 6 + 12);
        l_row_layout->addWidget(l_row.m_text, 1);

        QPushButton* l_del_btn = new QPushButton("Delete", l_row_widget);
        l_row_layout->addWidget(l_del_btn, 0, Qt::AlignTop);
        QObject::connect(l_del_btn, &QPushButton::clicked, this, [this, l_edge](){delete_sense(l_edge);});

        m_senses_layout->addWidget(l_row_widget);
        m_sense_rows.push_back(l_row);
    }
}

/**
 * @brief write the contents of the sense rows into the graph
 */
void M1MidPlane::LexiconEntryInterp::saveSenseRows(){
    for(const SenseRow& l_row : m_sense_rows){
        QString l_text = l_row.m_text->toPlainText().trimmed();
        if(l_text != l_row.m_sense->text()) l_row.m_sense->setText_lv1(l_text);
    }
}

/**
 * @brief full tree rebuild (structural change: sense added or removed)
 */
void M1MidPlane::LexiconEntryInterp::refreshTree(){
    if(m_tree_row != nullptr) emit m_tree_row->gotoVertex(nullptr, m_tree_row);
}

/**
 * @brief Save button: label and senses
 */
void M1MidPlane::LexiconEntryInterp::save_entry(){
    M1Store::Transaction l_archive_tx("Save lexicon entry");
    qCDebug(g_cat_interp_base).noquote() << "Saving lexicon entry" << m_myself->dbgShort();
    if(m_form.isNull()) return;

    QString l_label = m_label_edit->toPlainText().simplified();
    if(l_label != m_myself->text()) m_myself->setText_lv1(l_label);
    saveSenseRows();

    if(m_tree_row != nullptr) m_tree_row->performPostUpdate();
}

/**
 * @brief Add Sense button: new (empty) sense below the last one (right below the auto edge if none), @n = last @n + 1
 *
 * Pending edits in the form are saved first, since the form is rebuilt.
 */
void M1MidPlane::LexiconEntryInterp::add_sense(){
    M1Store::Transaction l_archive_tx("Add lexicon sense");
    if(m_form.isNull()) return;
    qCDebug(g_cat_interp_base).noquote() << "Adding sense to" << m_myself->dbgShort();

    saveSenseRows();

    QList<M1Store::Item_lv2*> l_senses = senseEdges();
    int l_n = l_senses.isEmpty() ? 1 : l_senses.last()->getTarget_lv2()->getField(M1Env::TEI_N_ATTR_SIID).toInt() + 1;
    if(l_n <= l_senses.size()) l_n = l_senses.size() + 1;

    M1Store::Item_lv2* l_sense = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, "");
    l_sense->setType(M1Env::LEXICON_SENSE_SIID);
    l_sense->setFieldEdge(QString::number(l_n), M1Env::TEI_N_ATTR_SIID);
    if(l_senses.isEmpty())
        m_myself->linkTo(l_sense, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_auto, M1Store::InsertionPoint::at_bottom);
    else
        m_myself->linkTo(l_sense, M1Env::OWNS_SIID, M1Store::InsertionPoint::below_specified, M1Store::InsertionPoint::at_bottom, l_senses.last());

    populateSenses();
    if(m_sense_rows.size() > 0) m_sense_rows.back().m_text->setFocus();
    refreshTree();
}

/**
 * @brief Delete button of a sense row: the OWNS edge (and its BLNGS reciprocal) is marked dead (EDGE_DEAD) and the senses
 * below it are renumbered (@n = @n of the sense above + 1)
 * @param p_edge the OWNS edge from this entry to the sense
 */
void M1MidPlane::LexiconEntryInterp::delete_sense(M1Store::Item_lv2* p_edge){
    M1Store::Transaction l_archive_tx("Delete lexicon sense");
    if(m_form.isNull()) return;
    M1Store::Item_lv2* l_sense = p_edge->getTarget_lv2();

    if(QMessageBox::question(m_form, "Delete Sense",
                              QString("Delete sense %1 \"%2\"?")
                                  .arg(l_sense->getField(M1Env::TEI_N_ATTR_SIID))
                                  .arg(M1Store::StorageStatic::maxLengthChop(l_sense->text(), 60))) != QMessageBox::Yes)
        return;

    qCDebug(g_cat_interp_base).noquote() << "Deleting sense" << l_sense->dbgShort() << "from" << m_myself->dbgShort();
    saveSenseRows();

    int l_index = senseEdges().indexOf(p_edge);
    p_edge->deleteEdge();

    // renumbering of the senses below the deleted one
    QList<M1Store::Item_lv2*> l_senses = senseEdges();
    for(int i = std::max(l_index, 0); i < l_senses.size(); i++){
        int l_n = i == 0 ? 1 : l_senses[i - 1]->getTarget_lv2()->getField(M1Env::TEI_N_ATTR_SIID).toInt() + 1;
        setOrClearField(l_senses[i]->getTarget_lv2(), M1Env::TEI_N_ATTR_SIID, QString::number(l_n));
    }

    populateSenses();
    refreshTree();
}

/** --------------------------------------------------------------- LexiconFolderInterp ---------------------------------
 * @brief LexiconFolderInterp::getOneIfMatch: full vertices of type LEXFL
 */
M1MidPlane::LexiconFolderInterp* M1MidPlane::LexiconFolderInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    M1_FUNC_ENTRY(g_cat_interp_base, QString("Will this be a LexiconFolderInterp? %1").arg(p_myself->dbgShort()))
    M1MidPlane::LexiconFolderInterp* l_ret = nullptr;
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::LEXICON_FOLDR_SIID))
        l_ret = new LexiconFolderInterp(p_myself);
    M1_FUNC_EXIT
    return l_ret;
}

M1MidPlane::LexiconFolderInterp::LexiconFolderInterp(M1Store::Item_lv2* p_myself) : M1MidPlane::Interp::Interp(p_myself){}

/**
 * @brief full category label of a lexicon folder, from its label ("terms", "name-<type>"), as given in "XML_TEI conventions.pdf"
 * ("terms" has no label there --> "Terms")
 *
 * @param p_folder_label the folder label
 * @return the category label (the folder label itself if unknown)
 */
QString M1MidPlane::LexiconFolderInterp::categoryLabel(const QString& p_folder_label){
    static const QMap<QString, QString> ls_labels = {
        {"terms",         "Terms"},
        {"name-place",    "Places and Physical Features"},
        {"name-deity",    "Deities, Heroes, and Celebrities"},
        {"name-artifact", "Artifacts and Buildings"},
        {"name-event",    "Historical Events"},
        {"name-ruler",    "Rulers, Dynasties, and officials"},
        {"name-people",   "Peoples, Ethnic Groups, and Organizations"},
        {"name-source",   "Primary Sources"},
        {"name-prophet",  "Prophets and Religious-Philosophical Figures"},
        {"name-scholar",  "Scholars"}};
    return ls_labels.value(p_folder_label, p_folder_label);
}

/**
 * @brief the entries (LEXEY) of this folder (live OWNS edges), ordered by key (NMTMK, case-insensitive, locale-aware)
 */
QList<M1Store::Item_lv2*> M1MidPlane::LexiconFolderInterp::entries() const{
    QList<M1Store::Item_lv2*> l_ret;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
            l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_ENTRY_SIID))
            l_ret.append(l_it.at()->getTarget_lv2());
    std::stable_sort(l_ret.begin(), l_ret.end(), [](M1Store::Item_lv2* p_a, M1Store::Item_lv2* p_b){
        return QString::localeAwareCompare(p_a->getField(M1Env::TEI_NAME_TERM_KEY_SIID).toLower(),
                                           p_b->getField(M1Env::TEI_NAME_TERM_KEY_SIID).toLower()) < 0;
    });
    return l_ret;
}

/**
 * @brief "<category label> [<folder label>] (<entry count>)"
 */
QString M1MidPlane::LexiconFolderInterp::inTreeDisplayText(const M1Store::Item_lv2* p_edge){
    int l_count = 0;
    for(M1Store::Item_lv2_iterator l_it = m_myself->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID) &&
            l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_ENTRY_SIID))
            l_count++;
    QString l_label(m_myself->text());
    return QString("%1 [%2] (%3)").arg(categoryLabel(l_label)).arg(l_label).arg(l_count);
}

/**
 * @brief table of the entries in key order: label without its "[category]" prefix, occurrence count,
 * first 10 words of the first sense
 */
QString M1MidPlane::LexiconFolderInterp::getHtmlVirtual(){
    static const QRegularExpression ls_re_prefix(R"(^\s*\[[^\]]*\]\s*)");
    static const QRegularExpression ls_re_space(R"(\s+)");
    QString l_label(m_myself->text());
    QList<M1Store::Item_lv2*> l_entries = entries();

    QString l_html = g_lexicon_link_css + QString("<h2>%1</h2>\n<p style=\"color: #555;\">[%2] — %3 entr%4</p>\n")
                         .arg(categoryLabel(l_label).toHtmlEscaped()).arg(l_label.toHtmlEscaped())
                         .arg(l_entries.size()).arg(l_entries.size() == 1 ? "y" : "ies");
    if(l_entries.isEmpty()) return l_html;

    l_html += "<table style=\"border-collapse: collapse;\">\n"
              "<tr><th style=\"text-align: left; padding: 0.2em 0.6em;\">Entry</th>"
              "<th style=\"text-align: right; padding: 0.2em 0.6em;\">Occ.</th>"
              "<th style=\"text-align: left; padding: 0.2em 0.6em;\">Definition</th></tr>\n";
    for(M1Store::Item_lv2* l_entry : l_entries){
        // occurrence count and first sense
        int l_occur_count = 0;
        M1Store::Item_lv2* l_first_sense = nullptr;
        for(M1Store::Item_lv2_iterator l_it = l_entry->getIteratorTop(); !l_it.beyondEnd(); l_it.next()){
            if(!l_it.at()->isFullEdge() || l_it.at()->isDead()) continue;
            if(l_it.at()->isOfType(M1Env::LEXICON_OOCUR_DOWN_SIID)) l_occur_count++;
            else if(l_first_sense == nullptr && l_it.at()->isOfType(M1Env::OWNS_SIID) && l_it.at()->getTarget_lv2()->isOfType(M1Env::LEXICON_SENSE_SIID))
                l_first_sense = l_it.at()->getTarget_lv2();
        }
        QString l_sense_start;
        if(l_first_sense != nullptr){
            QStringList l_words = QString(l_first_sense->text()).split(ls_re_space, Qt::SkipEmptyParts);
            l_sense_start = QStringList(l_words.mid(0, 10)).join(" ") + (l_words.size() > 10 ? " …" : "");
        }
        // entry name = internal link to the entry (MainWindow::internalLinkClicked() --> gotoVertex())
        l_html += QString("<tr><td style=\"padding: 0.2em 0.6em; vertical-align: top;\"><a href=\"%4item/%5\">%1</a></td>"
                          "<td style=\"padding: 0.2em 0.6em; vertical-align: top; text-align: right;\">%2</td>"
                          "<td style=\"padding: 0.2em 0.6em; vertical-align: top;\">%3</td></tr>\n")
                      .arg(QString(l_entry->text()).remove(ls_re_prefix).toHtmlEscaped())
                      .arg(l_occur_count)
                      .arg(l_sense_start.toHtmlEscaped())
                      .arg(M1Env::INTERNAL_LINK_PREFIX)
                      .arg(l_entry->item_id());
    }
    l_html += "</table>\n";
    return l_html;
}
