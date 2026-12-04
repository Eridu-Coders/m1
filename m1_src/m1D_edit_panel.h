#ifndef M1D_EDIT_PANEL_H
#define M1D_EDIT_PANEL_H

#include <QWidget>
#include <QString>

namespace M1UI{

/**
 * @brief Optional base class of the edit widgets returned by M1MidPlane::Interp::get_edit_widget()
 *
 * A plain QWidget is shown in the "Edit" tab and nothing more. An EditPanel can in addition (see MainWindow::editReceive()):
 * - give its own tab title (tabTitle()) and ask to be made the current tab (wantsFocus());
 * - lock the rest of the window while it works (busyChanged(): left panel and other tabs disabled);
 * - ask for the trees to be rebuilt after it changed the graph (graphChanged()), the Edit tab being left as it is.
 *
 * Generic (UI level): the function-specific panels derive from it at the C level.
 */
class EditPanel : public QWidget{
    Q_OBJECT
public:
    explicit EditPanel(QWidget* p_parent = nullptr) : QWidget(p_parent){}
    /// title of the tab showing the panel
    virtual QString tabTitle() const {return "Edit";}
    /// true: the panel's tab is made current when it is shown
    virtual bool wantsFocus() const {return false;}
signals:
    /// the panel started (true) or ended (false) some work during which the rest of the window must stay locked
    void busyChanged(bool p_busy);
    /// the panel has changed the graph: the trees must be rebuilt (the Edit tab stays)
    void graphChanged();
};

} // namespace M1UI

#endif // M1D_EDIT_PANEL_H
