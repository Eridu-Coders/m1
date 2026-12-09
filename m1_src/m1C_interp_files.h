#ifndef M1C_INTERP_FILES_H
#define M1C_INTERP_FILES_H

#include "m1C_interp.h"
#include "m1D_edit_panel.h"

#include <QIcon>
#include <QStringList>
#include <QPointer>

class QMimeData;

namespace M1MidPlane{

/**
 * @brief "Preview" tab of a file pointer (edit widget of FileInterp, see FileInterp::get_edit_widget())
 *
 * - PDF, HTML and the image formats of the web engine (PNG, JPEG, GIF, WebP, SVG, BMP, ICO, AVIF): web view of the file
 *   (built-in PDF viewer of the web engine);
 * - other images readable by Qt (QImageReader): scaled to the width of the tab;
 * - plain text (any text/plain MIME type: sources, CSV, ...): read-only text view, first MAX_TEXT_BYTES only.
 */
class FilePreviewPanel : public M1UI::EditPanel{
    Q_OBJECT
public:
    /// kinds of preview (see kindOf())
    enum class Kind{None, Web, Image, Text};
    /// size above which a text file is truncated in the preview
    static constexpr qint64 MAX_TEXT_BYTES = 4 * 1024 * 1024;
    static Kind kindOf(const QString& p_path);

    FilePreviewPanel(const QString& p_path, const Kind p_kind, QWidget* p_parent = nullptr);
    virtual QString tabTitle() const {return "Preview";}
    virtual bool wantsFocus() const {return true;}
};

/**
 * @brief Interp of the file pointers (FSFIL vertices): references to files of the file system, as in a file explorer
 *
 * Label = file name, absolute path in the FSPTH field (FILE_PATH_SIID). Shown with the icon the OS gives to files of its
 * type; double click opens it with the application associated to it by the OS (QDesktopServices). PDF, HTML, image and
 * plain text files are previewed in a "Preview" tab (FilePreviewPanel) instead of the Edit tab.
 *
 * Import (importFiles()): Drag & Drop of files from a file manager onto a tree row (any mode, see TreeRow::dropEvent()),
 * or "Import Files..." in the context menu of folders, persons and organizations (registered by init()). A file already
 * pointed to by an FSFIL vertex (same absolute path) is not duplicated: the existing vertex is linked.
 *
 * \todo organizations (ORGN_) have no Interp subclass yet: the "Import Files..." action is offered on them by type only
 */
class FileInterp : public Interp{
    Q_OBJECT
private:
    QIcon m_icon;                           ///< icon of the file type, as per the OS (see vertexIcon())
    QPointer<FilePreviewPanel> m_preview;   ///< "Preview" tab (created by get_edit_widget())
public:
    static void init();
    static FileInterp* getOneIfMatch(M1Store::Item_lv2* p_myself);
    static QStringList localFiles(const QMimeData* p_mime);
    static bool acceptsFiles(const M1Store::Item_lv2* p_parent);
    static void importFiles(M1Store::Item_lv2* p_parent, const QStringList& p_paths, M1UI::TreeDisplay* p_tree,
                            M1Store::Item_lv2* p_edge_above = nullptr, const bool p_at_top = false);
    static void importFilesDialog(M1Store::Item_lv2* p_parent, M1UI::TreeDisplay* p_tree);

    FileInterp(M1Store::Item_lv2* p_myself);
    ~FileInterp();
    virtual QWidget* get_edit_widget();
    virtual QString className() {return "FileInterp";}
    virtual QIcon* vertexIcon(const M1Store::Item_lv2* p_edge = nullptr);
    virtual bool displayOpenClose(){ return false; }
    virtual QString getHtmlVirtual();
    virtual bool doubleClicked();
    virtual bool internalLink(const QString& p_action, const QStringList& p_args, QString& p_element_id, QString& p_html);

    /// size above which a text file is not sent to an AI chat (see textContent())
    static constexpr qint64 MAX_CONTEXT_BYTES = 2 * 1024 * 1024;
    static bool isFile(const M1Store::Item_lv2* p_item);
    static QString filePath(const M1Store::Item_lv2* p_item);
    static bool textContent(const QString& p_path, QString& p_text, QString& p_error);

    QString path() const;
    bool openFile(QString* p_error = nullptr);
};

} // namespace M1MidPlane

#endif // M1C_INTERP_FILES_H
