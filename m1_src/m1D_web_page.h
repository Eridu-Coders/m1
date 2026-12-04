#ifndef M1D_WEB_PAGE_H
#define M1D_WEB_PAGE_H

#include <QWebEnginePage>
#include <QTimer>
#include <QUrl>
#include <functional>

namespace M1UI{

/**
 * @brief Page of the m1 HTML views: clicks on internal links (host M1Env::INTERNAL_LINK_HOST, see
 * MainWindow::internalLinkClicked()) are handed to a callback instead of being followed; every other navigation proceeds
 * normally. Used by the HTML view of the main window and by the HTML views of the edit panels (e.g. the AI chat panel)
 */
class WebPage : public QWebEnginePage {
    Q_OBJECT
    std::function<void(const QUrl&)> m_on_internal_link;
public:
    /// constructor; p_on_internal_link receives the URL of each internal link clicked (called later, from the event loop)
    WebPage(std::function<void(const QUrl&)> p_on_internal_link, QObject* p_parent) :
        QWebEnginePage(p_parent), m_on_internal_link(p_on_internal_link) {}
protected:
    bool acceptNavigationRequest(const QUrl& p_url, NavigationType p_type, bool p_is_main_frame) override;
};

} // namespace M1UI

#endif // M1D_WEB_PAGE_H
