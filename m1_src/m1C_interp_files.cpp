#include "m1C_interp_files.h"
#include "m1C_tei_actions.h"
#include "m1D_tree_display.h"
#include "m1D_main_window.h"
#include "m1A_env.h"
#include "m1B_graph_init.h"
#include "m1B_lv2_iterators.h"
#include "m1B_archive.h"

#include <QMenu>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileIconProvider>
#include <QDesktopServices>
#include <QMimeData>
#include <QDateTime>
#include <QLocale>
#include <QUrl>
#include <QTimer>
#include <QMimeDatabase>
#include <QImageReader>
#include <QVBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QPlainTextEdit>
#include <QFontDatabase>
#include <QFile>
#include <QWebEngineView>
#include <QWebEngineSettings>
#include <QStringDecoder>

Q_LOGGING_CATEGORY(g_cat_interp_files, "interp.files")

/** --------------------------------------------------------------- FilePreviewPanel ----------------------------------
 * @brief Kind of preview of a file, from its MIME type (content and name, see QMimeDatabase)
 * @param p_path the file
 * @return the kind (None: no preview, or the file does not exist)
 */
M1MidPlane::FilePreviewPanel::Kind M1MidPlane::FilePreviewPanel::kindOf(const QString& p_path){
    // image formats displayed by the web engine itself
    static const QStringList ls_web_images = {"image/png", "image/jpeg", "image/gif", "image/webp", "image/svg+xml",
                                              "image/bmp", "image/vnd.microsoft.icon", "image/x-icon", "image/avif"};
    const QFileInfo l_info(p_path);
    if(!l_info.isFile()) return Kind::None;
    const QMimeType l_mime = QMimeDatabase().mimeTypeForFile(l_info);
    // order matters: HTML and SVG also inherit text/plain
    if(l_mime.inherits("application/pdf") || l_mime.inherits("text/html") || l_mime.inherits("application/xhtml+xml"))
        return Kind::Web;
    for(const QString& l_type : ls_web_images) if(l_mime.inherits(l_type)) return Kind::Web;
    if(l_mime.name().startsWith("image/") && QImageReader::supportedMimeTypes().contains(l_mime.name().toLatin1()))
        return Kind::Image;
    if(l_mime.inherits("text/plain")) return Kind::Text;
    return Kind::None;
}

/**
 * @brief Builds the preview of a file
 * @param p_path the file
 * @param p_kind its kind of preview (see kindOf(), not None)
 * @param p_parent parent widget
 */
M1MidPlane::FilePreviewPanel::FilePreviewPanel(const QString& p_path, const Kind p_kind, QWidget* p_parent) : M1UI::EditPanel(p_parent){
    QVBoxLayout* l_layout = new QVBoxLayout(this);
    l_layout->setContentsMargins(0, 0, 0, 0);
    QLabel* l_title = new QLabel(this);
    l_title->setTextFormat(Qt::PlainText);
    l_title->setText(p_path);
    l_title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    l_layout->addWidget(l_title);

    if(p_kind == Kind::Web){
        QWebEngineView* l_view = new QWebEngineView(this);
        // built-in PDF viewer of the web engine
        l_view->settings()->setAttribute(QWebEngineSettings::PluginsEnabled, true);
        l_view->settings()->setAttribute(QWebEngineSettings::PdfViewerEnabled, true);
        l_view->settings()->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
        l_view->load(QUrl::fromLocalFile(p_path));
        l_layout->addWidget(l_view, 1);
    }
    else if(p_kind == Kind::Image){
        QImageReader l_reader(p_path);
        l_reader.setAutoTransform(true);
        const QImage l_image = l_reader.read();
        QLabel* l_label = new QLabel(this);
        l_label->setAlignment(Qt::AlignCenter);
        if(l_image.isNull()) l_label->setText(QString("Cannot read the image: %1").arg(l_reader.errorString()));
        else l_label->setPixmap(QPixmap::fromImage(l_image));
        QScrollArea* l_scroll = new QScrollArea(this);
        l_scroll->setWidget(l_label);
        l_scroll->setAlignment(Qt::AlignCenter);
        l_layout->addWidget(l_scroll, 1);
    }
    else{
        QPlainTextEdit* l_text = new QPlainTextEdit(this);
        l_text->setReadOnly(true);
        l_text->setLineWrapMode(QPlainTextEdit::NoWrap);
        l_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        QFile l_file(p_path);
        if(!l_file.open(QIODevice::ReadOnly))
            l_text->setPlainText(QString("Cannot open the file: %1").arg(l_file.errorString()));
        else{
            const QByteArray l_bytes = l_file.read(MAX_TEXT_BYTES);
            QString l_content = QString::fromUtf8(l_bytes);
            if(l_file.size() > MAX_TEXT_BYTES)
                l_content += QString("\n\n[... truncated: first %1 of %2 shown ...]")
                                 .arg(QLocale().formattedDataSize(MAX_TEXT_BYTES), QLocale().formattedDataSize(l_file.size()));
            l_text->setPlainText(l_content);
        }
        l_layout->addWidget(l_text, 1);
    }
}

/** --------------------------------------------------------------- FileInterp (statics) ------------------------------
 * @brief Initialization of the file pointer module (called by Interp::init()): "Import Files..." in the context menu of
 * folders (FOLDR), persons (PERSN) and organizations (ORGN_), see acceptsFiles()
 */
void M1MidPlane::FileInterp::init(){
    registerContextActions([](QMenu& p_menu, const std::shared_ptr<Interp>& p_interp, M1UI::TreeDisplay* p_tree){
        M1Store::Item_lv2* l_target = p_interp->myself();
        if(!l_target->isFullVertex() ||
           !(l_target->isOfType(M1Env::FOLDER_SIID) || l_target->isOfType(M1Env::PERS_TYPE_SIID) || l_target->isOfType(M1Env::ORG_TYPE_SIID)))
            return;
        QObject::connect(p_menu.addAction("Import Files..."), &QAction::triggered, p_tree, [l_target, p_tree](){importFilesDialog(l_target, p_tree);});
    });
}

/**
 * @brief FileInterp if the item is a file pointer (FSFIL vertex)
 * @param p_myself the item
 * @return a new FileInterp, or nullptr
 */
M1MidPlane::FileInterp* M1MidPlane::FileInterp::getOneIfMatch(M1Store::Item_lv2* p_myself){
    if(p_myself->isFullVertex() && p_myself->isOfType(M1Env::FILE_SIID)) return new FileInterp(p_myself);
    return nullptr;
}

/**
 * @brief The local files of a drag & drop payload (e.g. files dragged from a file manager)
 * @param p_mime the payload
 * @return their paths (empty if none, e.g. a drag from one of the m1 trees)
 */
QStringList M1MidPlane::FileInterp::localFiles(const QMimeData* p_mime){
    QStringList l_paths;
    if(p_mime == nullptr || !p_mime->hasUrls()) return l_paths;
    for(const QUrl& l_url : p_mime->urls())
        if(l_url.isLocalFile()) l_paths.append(l_url.toLocalFile());
    return l_paths;
}

/**
 * @brief Whether files may be dropped onto / imported under a vertex: any full vertex outside TEI data
 * @param p_parent the vertex
 * @return true if accepted
 */
bool M1MidPlane::FileInterp::acceptsFiles(const M1Store::Item_lv2* p_parent){
    return p_parent != nullptr && p_parent->isFullVertex() && !TEIActions::isTeiNode(p_parent);
}

/**
 * @brief Creates (or reuses) the file pointers of some files and links them under a vertex (OWNS), in the given order
 *
 * A file already pointed to by an FSFIL vertex (same absolute path) is linked again, not duplicated; one already owned
 * by p_parent is skipped. Folders and missing files are skipped. The skipped items are listed in a message box. The
 * main window is then refreshed (deferred: the caller may be a tree row deleted by the refresh)
 * @param p_parent the owner
 * @param p_paths the paths of the files
 * @param p_tree the tree the import was started from
 * @param p_edge_above the first file goes below this edge of p_parent's ring (nullptr: see p_at_top)
 * @param p_at_top no p_edge_above: at the top of the ring if true, at its bottom otherwise
 */
void M1MidPlane::FileInterp::importFiles(M1Store::Item_lv2* p_parent, const QStringList& p_paths, M1UI::TreeDisplay* p_tree,
                                         M1Store::Item_lv2* p_edge_above, const bool p_at_top){
    if(!acceptsFiles(p_parent) || p_paths.isEmpty()) return;

    // existing file pointers: absolute path --> vertex
    QMap<QString, M1Store::Item_lv2*> l_existing;
    M1Store::Item_lv2* l_file_type = M1Store::Item_lv2::getExisting(M1Env::FILE_SIID);
    for(M1Store::Item_lv2_iterator l_it = l_file_type->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::ITO_SIID)){
            M1Store::Item_lv2* l_file = l_it.at()->getTarget_lv2();
            l_existing.insert(l_file->getField(M1Env::FILE_PATH_SIID), l_file);
        }
    // files already owned by the parent
    QSet<M1Env::ItemID> l_owned;
    for(M1Store::Item_lv2_iterator l_it = p_parent->getIteratorTop(); !l_it.beyondEnd(); l_it.next())
        if(l_it.at()->isFullEdge() && !l_it.at()->isDead() && l_it.at()->isOfType(M1Env::OWNS_SIID))
            l_owned.insert(l_it.at()->getTarget_lv2()->item_id());

    QStringList l_skipped;
    int l_count = 0;
    {
        M1Store::Transaction l_archive_tx(QString("Import files into %1").arg(p_parent->text()));
        M1Store::Item_lv2* l_edge_above = p_edge_above;
        bool l_at_top = p_at_top;
        for(const QString& l_path_raw : p_paths){
            const QFileInfo l_info(l_path_raw);
            if(!l_info.exists()){
                l_skipped.append(QString("%1 (not found)").arg(l_path_raw));
                continue;
            }
            if(l_info.isDir()){
                l_skipped.append(QString("%1 (folder)").arg(l_path_raw));
                continue;
            }
            const QString l_path = l_info.absoluteFilePath();
            M1Store::Item_lv2* l_file = l_existing.value(l_path, nullptr);
            if(l_file != nullptr && l_owned.contains(l_file->item_id())){
                l_skipped.append(QString("%1 (already there)").arg(l_path));
                continue;
            }
            if(l_file == nullptr){
                l_file = M1Store::Item_lv2::getNew(M1Env::FULL_VERTEX, l_info.fileName());
                l_file->setType(M1Env::FILE_SIID);
                l_file->setFieldEdge(l_path, M1Env::FILE_PATH_SIID);
                l_existing.insert(l_path, l_file);
            }
            qCDebug(g_cat_interp_files) << "Importing file" << l_path << "under" << p_parent->dbgShort();
            // each file below the previous one: the drop order is kept
            l_edge_above = p_parent->linkTo(l_file, M1Env::OWNS_SIID, l_edge_above, l_at_top);
            l_at_top = false;
            l_owned.insert(l_file->item_id());
            l_count++;
        }
    }
    if(!l_skipped.isEmpty())
        QMessageBox::information(p_tree, "Import Files", QString("%1 file(s) imported. Skipped:\n%2").arg(l_count).arg(l_skipped.join("\n")));
    if(l_count > 0) QTimer::singleShot(0, p_tree->mainWindow(), &M1UI::MainWindow::refresh);
}

/**
 * @brief Context menu "Import Files...": file selection dialog (several files), then importFiles() at the bottom of p_parent
 * @param p_parent the owner of the new file pointers
 * @param p_tree the tree the menu was opened from
 */
void M1MidPlane::FileInterp::importFilesDialog(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree){
    static QString ls_last_dir;
    const QStringList l_paths = QFileDialog::getOpenFileNames(p_tree, QString("Import Files into \"%1\"").arg(p_parent->text()), ls_last_dir);
    if(l_paths.isEmpty()) return;
    ls_last_dir = QFileInfo(l_paths.first()).absolutePath();
    importFiles(p_parent, l_paths, p_tree);
}

/** --------------------------------------------------------------- FileInterp ----------------------------------------
 * @brief Icon of the file type, as per the OS (generic file icon if the OS has none)
 * @param p_myself the FSFIL vertex
 */
M1MidPlane::FileInterp::FileInterp(M1Store::Item_lv2* p_myself) : Interp(p_myself){
    static QFileIconProvider ls_provider;
    m_icon = ls_provider.icon(QFileInfo(path()));
    if(m_icon.isNull()) m_icon = ls_provider.icon(QFileIconProvider::File);
}

/// the preview tab, if any, goes with the Interp
M1MidPlane::FileInterp::~FileInterp(){
    if(m_preview != nullptr) m_preview->deleteLater();
}

/**
 * @brief Edit widget: the "Preview" tab for the files that have one (see FilePreviewPanel::kindOf()), built once and
 * kept; the generic Edit tab otherwise
 */
QWidget* M1MidPlane::FileInterp::get_edit_widget(){
    if(m_preview != nullptr) return m_preview;
    const QString l_path = path();
    const FilePreviewPanel::Kind l_kind = FilePreviewPanel::kindOf(l_path);
    if(l_kind == FilePreviewPanel::Kind::None) return Interp::get_edit_widget();
    m_preview = new FilePreviewPanel(l_path, l_kind);
    return m_preview;
}

/// absolute path of the file (FSPTH field)
QString M1MidPlane::FileInterp::path() const{
    return filePath(m_myself);
}

/// true if the item is a file pointer (FSFIL vertex)
bool M1MidPlane::FileInterp::isFile(const M1Store::Item_lv2* p_item){
    return p_item != nullptr && p_item->isFullVertex() && p_item->isOfType(M1Env::FILE_SIID);
}

/// absolute path of the file a file pointer (FSFIL vertex) points to (FSPTH field)
QString M1MidPlane::FileInterp::filePath(const M1Store::Item_lv2* p_item){
    return p_item->getField(M1Env::FILE_PATH_SIID);
}

/**
 * @brief Reads a text file, e.g. to send it to an AI chat as part of its context
 *
 * A file is text if its MIME type inherits text/plain or, when the OS does not know its type (e.g. Ink scripts, .ink),
 * if its content is valid UTF-8 without NUL characters. HTML/XML files count as text too.
 * @param p_path the file
 * @param p_text receives the content (UTF-8 decoded, line ends normalized to \n)
 * @param p_error receives the reason of a failure
 * @return true if read
 */
bool M1MidPlane::FileInterp::textContent(const QString& p_path, QString& p_text, QString& p_error){
    const QFileInfo l_info(p_path);
    if(!l_info.isFile()){ p_error = QString("file not found: %1").arg(p_path); return false; }
    if(l_info.size() > MAX_CONTEXT_BYTES){
        p_error = QString("file too large (%1 bytes, max. %2): %3").arg(l_info.size()).arg(MAX_CONTEXT_BYTES).arg(p_path);
        return false;
    }
    const QMimeType l_mime = QMimeDatabase().mimeTypeForFile(l_info);
    const bool l_known_text = l_mime.inherits("text/plain");
    if(!l_known_text && !l_mime.isDefault() && !l_mime.inherits("application/octet-stream")){
        p_error = QString("not a text file (%1): %2").arg(l_mime.name(), p_path);
        return false;
    }
    QFile l_file(p_path);
    if(!l_file.open(QIODevice::ReadOnly)){ p_error = QString("cannot read %1: %2").arg(p_path, l_file.errorString()); return false; }
    const QByteArray l_bytes = l_file.readAll();
    QStringDecoder l_decoder(QStringDecoder::Utf8);
    QString l_text = l_decoder.decode(l_bytes);
    if(l_decoder.hasError() || l_bytes.contains('\0')){
        p_error = QString("not a UTF-8 text file: %1").arg(p_path);
        return false;
    }
    if(l_text.startsWith(QChar(0xFEFF))) l_text.remove(0, 1);      // BOM
    l_text.replace("\r\n", "\n");
    p_text = l_text;
    return true;
}

/// icon of the file type, as per the OS
QIcon* M1MidPlane::FileInterp::vertexIcon(const M1Store::Item_lv2*){
    return &m_icon;
}

/**
 * @brief Opens the file with the application associated to its type by the OS
 * @param p_error receives the reason of a failure (may be nullptr)
 * @return true if opened
 */
bool M1MidPlane::FileInterp::openFile(QString* p_error){
    const QString l_path = path();
    QString l_error;
    if(!QFileInfo::exists(l_path)) l_error = QString("File not found:\n%1").arg(l_path);
    else if(!QDesktopServices::openUrl(QUrl::fromLocalFile(l_path))) l_error = QString("No application could open:\n%1").arg(l_path);
    if(p_error != nullptr) *p_error = l_error;
    return l_error.isEmpty();
}

/// double click: the file is opened (warning if it cannot be)
bool M1MidPlane::FileInterp::doubleClicked(){
    QString l_error;
    if(!openFile(&l_error)) QMessageBox::warning(nullptr, "Open File", l_error);
    return true;
}

/**
 * @brief HTML: file name, path, size, last modification, "Open" link (see internalLink())
 */
QString M1MidPlane::FileInterp::getHtmlVirtual(){
    const QString l_path = path();
    const QFileInfo l_info(l_path);
    QString l_html = QString("<h4>%1</h4>\n<table>\n").arg(QString(m_myself->text()).toHtmlEscaped());
    l_html += QString("<tr><td>Path</td><td>:</td><td>%1</td></tr>\n").arg(l_path.toHtmlEscaped());
    if(l_info.exists()){
        l_html += QString("<tr><td>Size</td><td>:</td><td>%1</td></tr>\n").arg(QLocale().formattedDataSize(l_info.size()));
        l_html += QString("<tr><td>Modified</td><td>:</td><td>%1</td></tr>\n")
                      .arg(QLocale().toString(l_info.lastModified(), QLocale::ShortFormat));
        l_html += "</table>\n";
        l_html += QString("<p id=\"m1-file-open\"><a href=\"%1open/%2\">Open</a> (or double click the row in the tree)</p>\n")
                      .arg(M1Env::INTERNAL_LINK_PREFIX).arg(m_myself->item_id());
    }
    else
        l_html += "</table>\n<p id=\"m1-file-open\"><b>File not found</b> (moved or deleted?)</p>\n";
    return l_html;
}

/**
 * @brief "Open" link (https://m1.invalid/open/<ItemID>): opens the file; the link is replaced by the outcome
 * @param p_action "open" (anything else is not handled)
 * @param p_args none
 * @param p_element_id receives "m1-file-open"
 * @param p_html receives the outcome
 * @return true if handled
 */
bool M1MidPlane::FileInterp::internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html){
    if(p_action != "open") return false;
    QString l_error;
    p_element_id = "m1-file-open";
    if(openFile(&l_error))
        p_html = QString("<p id=\"m1-file-open\"><a href=\"%1open/%2\">Open</a> (opened)</p>").arg(M1Env::INTERNAL_LINK_PREFIX).arg(m_myself->item_id());
    else
        p_html = QString("<p id=\"m1-file-open\"><b>%1</b></p>").arg(l_error.toHtmlEscaped().replace("\n", " "));
    return true;
}
