#pragma once
#include <LayerShellQt/Window>
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMimeData>
#include <QPainter>
#include <QPointer>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QTranslator>
#include <QUrl>
#include <QWidget>

using Layer = LayerShellQt::Window;
void setupLayer(QWidget *w, QScreen *screen, const QString &scope, Layer::Layer layer, Layer::KeyboardInteractivity keys);
void dispatch(const QString &expression);
void focusDialog(QWidget *dialog);
QImage preview(quint32 address);
QFont uiFont(int pixels, QFont::Weight weight = QFont::Normal);
void message(const QString &title, const QString &text);
QString ui(const char *en, const char *tr);
bool inTurkish();

struct Entry {
    QFileInfo info;
    QIcon icon;
    QString name, output;
    int column = -1, row = -1;
};
class Desktop;
class Overview;
class Shell : public QObject {
  public:
    Shell();
    bool start(const QString &socketName);
    void screensChanged();
    void refresh();
    void scheduleRefresh();
    void overview();
    void place(const QStringList &paths, const QString &output, int col, int row);
    void open(const QString &path);
    void transfer(const QList<QUrl> &urls, const QString &folder, bool move);
    void trash(const QList<QUrl> &urls);
    void setSelection(const QSet<QString> &paths);
    void saveLayout();
    void redraw();
    void requestLayout();
    void setLanguage(bool turkish, bool save = true);
    QList<QUrl> selectionUrls() const;
    QString folder;
    QSettings layout;
    QList<Entry> items;
    QSet<QString> selected;
    QHash<QString, Desktop *> desktops;
    QPointer<Overview> chooser;
    bool hidden = false, dragging = false;

  private:
    QFileSystemWatcher watcher;
    QTimer refreshTimer, layoutTimer;
    QLocalServer server;
    QTranslator translations;
};
class Desktop : public QWidget {
  public:
    static constexpr int CELL_W = 112, CELL_H = 112, LEFT = 16, TOP = 54;
    Desktop(Shell *owner, QScreen *screen);
    int columns() const;
    int rows() const;
    void clampPage();
    QString output;
    int page = 0;

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void dragEnterEvent(QDragEnterEvent *) override;
    void dragMoveEvent(QDragMoveEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void dropEvent(QDropEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void wheelEvent(QWheelEvent *) override;

  private:
    Shell *s;
    QRect cell(const Entry &item) const;
    QString atPoint(QPoint p) const;
    int lastPage() const;
    void menu(QPoint p, QString file);
    void create(bool directory, QPoint p);
    void addApplication(QPoint p);
    void renameFile(const QString &file);
    void clipboardCopy(bool cut);
    void paste(const QString &dest);
    void dragSelection(const QString &file);
    void removeSelection();
    void chooseDirection(int dx, int dy);
    void startSelect(QPoint point, Qt::KeyboardModifiers modifiers);
    QPoint start, end;
    QSet<QString> previous;
    QString hover, pressed, cursorFile, folderTarget;
    bool band = false, down = false, add = false, collapse = false;
};

struct Card {
    QString stable, title, app, desk, monitor;
    quint32 handle = 0;
    int rank = 0;
    bool minimized = false, floating = false, transparent = false, protectedContent = false;
    QIcon icon;
    QImage image;
    QRect box;
};
class Overview : public QWidget {
  public:
    Overview(Shell *owner, QScreen *screen, int workspace);
    void reload();
    void advance(int step);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    bool event(QEvent *) override;
    void resizeEvent(QResizeEvent *) override;

  private:
    void arrange();
    void select(int index);
    void activate(int index);
    void dismiss(const QString &cmd = {});
    void requestPreviews();
    void filter();
    int findCard(QPoint p) const;
    void watchEvents();
    Shell *s;
    QList<Card> windows;
    QList<int> shown;
    QString search, output, error;
    int index = 0, pageSize = 6, columns = 3, hover = -1, desk = 1;
    QSet<int> occupied;
    QRect desks[10], closeButton;
    bool loading = true, pending = false, closing = false;
    QTimer eventsTimer;
    QLocalSocket events;
    QSet<QString> requested;
};
