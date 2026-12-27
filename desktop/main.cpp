#include "masa.h"
#include <KIO/CopyJob>
#include <KIO/JobUiDelegate>
#include <KIO/JobUiDelegateFactory>
#include <QClipboard>
#include <QDesktopServices>
#include <QFileIconProvider>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLibraryInfo>
#include <QLocale>
#include <QLockFile>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <QThreadPool>
#include <QWindow>
#include <algorithm>
#include <unistd.h>

static bool turkishUI = false;
bool inTurkish() {
    return turkishUI;
}
QString ui(const char *en, const char *tr) {
    return QString::fromUtf8(turkishUI ? tr : en);
}
void Shell::setLanguage(bool turkish, bool save) {
    turkishUI = turkish;
    if (!translations.isEmpty())
        qApp->removeTranslator(&translations);
    if (turkish && translations.load("qtbase_tr", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        qApp->installTranslator(&translations);
    qApp->setApplicationDisplayName(ui("Desktop", "Masaüstü"));
    if (save) {
        layout.setValue("language", turkish ? "tr" : "en");
        layout.sync();
        refresh();
        if (chooser)
            chooser->update();
    }
}
QFont uiFont(int pixels, QFont::Weight weight) {
    QFont f("Noto Sans");
    f.setPixelSize(pixels);
    f.setWeight(weight);
    return f;
}
void message(const QString &title, const QString &text) {
    QProcess::startDetached("/usr/bin/notify-send",
                            {"-a", ui("Desktop", "Masaüstü"), "-i", "user-desktop", "--", title, text.toHtmlEscaped()});
}
void setupLayer(QWidget *w, QScreen *screen, const QString &scope, Layer::Layer layer, Layer::KeyboardInteractivity keys) {
    w->setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    w->setAttribute(Qt::WA_TranslucentBackground);
    w->setAttribute(Qt::WA_ShowWithoutActivating, keys != Layer::KeyboardInteractivityExclusive);
    w->setScreen(screen);
    w->resize(screen->size());
    w->winId();
    auto l = Layer::get(w->windowHandle());
    l->setScope(scope);
    l->setScreen(screen);
    l->setWantsToBeOnActiveScreen(false);
    l->setLayer(layer);
    l->setAnchors(Layer::Anchors(Layer::AnchorTop) | Layer::AnchorLeft | Layer::AnchorBottom | Layer::AnchorRight);
    l->setDesiredSize(QSize(0, 0));
    l->setExclusiveZone(-1);
    l->setKeyboardInteractivity(keys);
    l->setActivateOnShow(keys == Layer::KeyboardInteractivityExclusive);
    w->setMouseTracking(true);
    w->setFocusPolicy(Qt::StrongFocus);
}
void dispatch(const QString &expression) {
    if (expression.isEmpty())
        return;
    QProcess::startDetached("hyprctl", {"dispatch", expression});
}
void focusDialog(QWidget *dialog) {
    // On-demand layer focus can survive a menu closing and swallow typing.
    // Ask only for a mapped dialog belonging to this shell process.
    QTimer::singleShot(130, dialog, [dialog] {
        if (dialog->isVisible() && !dialog->isActiveWindow())
            dispatch(QString("hl.dsp.focus({ window = 'pid:%1' })").arg(QCoreApplication::applicationPid()));
    });
}
Shell::Shell()
    : folder(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)),
      layout(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/hypr-masa/yerlesim.ini", QSettings::IniFormat) {
    const auto language = layout.value("language", qEnvironmentVariable("BETTERLAND_LANG", QLocale::system().name())).toString();
    setLanguage(language.startsWith("tr", Qt::CaseInsensitive), false);
    if (folder.isEmpty() || QDir::cleanPath(folder) == QDir::homePath())
        folder = QDir::homePath() + "/Desktop";
    QDir().mkpath(folder);
    hidden = layout.value("showHidden", false).toBool();
    refreshTimer.setSingleShot(true);
    layoutTimer.setSingleShot(true);
    connect(&refreshTimer, &QTimer::timeout, this, [this] { refresh(); });
    connect(&layoutTimer, &QTimer::timeout, this, [this] { saveLayout(); });
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, [this] { scheduleRefresh(); });
    connect(qApp, &QGuiApplication::screenAdded, this, [this] { QTimer::singleShot(120, this, [this] { screensChanged(); }); });
    connect(qApp, &QGuiApplication::screenRemoved, this, [this](QScreen *screen) {
        if (chooser && chooser->screen() == screen)
            chooser->close();
        if (auto d = desktops.take(screen->name())) {
            d->hide();
            d->deleteLater();
        }
        QTimer::singleShot(200, this, [this] { screensChanged(); });
    });
}
bool Shell::start(const QString &socketName) {
    server.setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(socketName);
    if (!server.listen(socketName))
        return false;
    connect(&server, &QLocalServer::newConnection, this, [this] {
        while (auto socket = server.nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            auto receive = [this, socket] {
                if (socket->bytesAvailable() > 64) {
                    socket->disconnectFromServer();
                    return;
                }
                if (!socket->canReadLine())
                    return;
                const auto line = socket->readLine().trimmed();
                if (line == "overview")
                    overview();
                if (line == "refresh")
                    scheduleRefresh();
                socket->write("ok\n");
                socket->disconnectFromServer();
            };
            connect(socket, &QLocalSocket::readyRead, socket, receive);
            receive();
            QTimer::singleShot(1200, socket, &QLocalSocket::disconnectFromServer);
        }
    });
    screensChanged();
    return true;
}
void Shell::screensChanged() {
    for (auto screen : QGuiApplication::screens()) {
        if (screen->name().isEmpty() || desktops.contains(screen->name()))
            continue;
        auto d = new Desktop(this, screen);
        desktops.insert(screen->name(), d);
        d->show();
        connect(screen, &QScreen::geometryChanged, d, [this] { scheduleRefresh(); });
    }
    refresh();
}
void Shell::scheduleRefresh() {
    refreshTimer.start(110);
}
void Shell::requestLayout() {
    layoutTimer.start(80);
}
void Shell::redraw() {
    for (auto d : std::as_const(desktops))
        d->update();
}
void Shell::setSelection(const QSet<QString> &paths) {
    if (paths != selected) {
        selected = paths;
        redraw();
    }
}
QList<QUrl> Shell::selectionUrls() const {
    QList<QUrl> result;
    for (const auto &e : items)
        if (selected.contains(e.info.absoluteFilePath()))
            result << QUrl::fromLocalFile(e.info.absoluteFilePath());
    return result;
}
static QString fileKey(const QString &file) {
    return "items/" + QString::fromLatin1(QUrl::toPercentEncoding(QFileInfo(file).fileName()));
}
static QString cellKey(const QString &out, int x, int y) {
    return out + "/" + QString::number(x) + "/" + QString::number(y);
}
void Shell::refresh() {
    if (dragging) {
        scheduleRefresh();
        return;
    }
    if (desktops.isEmpty())
        return;
    if (!watcher.directories().contains(folder))
        watcher.addPath(folder);
    const auto trash = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/Trash/files";
    if (QDir(trash).exists() && !watcher.directories().contains(trash))
        watcher.addPath(trash);
    QString primary = qEnvironmentVariable("BETTERLAND_OUTPUT");
    if (!desktops.contains(primary) && qApp->primaryScreen())
        primary = qApp->primaryScreen()->name();
    if (!desktops.contains(primary))
        primary = desktops.constBegin().key();
    QDir::Filters filt = QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System;
    if (hidden)
        filt |= QDir::Hidden;
    const auto files = QDir(folder).entryInfoList(filt, QDir::DirsFirst | QDir::Name | QDir::IgnoreCase | QDir::LocaleAware);
    QMimeDatabase db;
    QSet<QString> seen, used;
    items.clear();
    for (const auto &f : files) {
        if (f.fileName() == ".directory")
            continue;
        Entry e;
        e.info = f;
        e.name = f.fileName();
        e.output = primary;
        const auto path = f.absoluteFilePath();
        seen.insert(path);
        const auto pos = layout.value(fileKey(path)).toStringList();
        if (pos.size() == 3 && desktops.contains(pos[0])) {
            e.output = pos[0];
            const int c = pos[1].toInt(), r = pos[2].toInt();
            auto d = desktops.value(e.output);
            if (c >= 0 && c < d->columns() && r >= 0 && r < qMax(1000, int(files.size())) && !used.contains(cellKey(e.output, c, r))) {
                e.column = c;
                e.row = r;
                used.insert(cellKey(e.output, c, r));
            }
        }
        if (f.isDir())
            e.icon = QIcon::fromTheme("folder");
        else if (f.suffix() == "desktop" && f.isFile() && f.size() < 262144) {
            QSettings ini(path, QSettings::IniFormat);
            ini.beginGroup("Desktop Entry");
            QString label = ini.value(inTurkish() ? "Name[tr]" : "Name[en]", ini.value("Name")).toString();
            if (!label.isEmpty())
                e.name = label;
            QString icon = ini.value("Icon").toString();
            if (f.fileName() == "betterland-trash.desktop" &&
                !QDir(trash).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot) &&
                QIcon::hasThemeIcon("user-trash-full"))
                icon = "user-trash-full";
            if (icon.startsWith('/'))
                e.icon = QIcon(icon);
            else
                e.icon = QIcon::fromTheme(icon);
        } else {
            auto mime = db.mimeTypeForFile(f, QMimeDatabase::MatchExtension);
            e.icon = QIcon::fromTheme(mime.iconName(), QIcon::fromTheme(mime.genericIconName()));
        }
        if (e.icon.isNull())
            e.icon = QIcon::fromTheme("text-x-generic");
        items.append(e);
    }
    QHash<QString, int> next;
    for (auto &e : items) {
        if (e.column >= 0)
            continue;
        auto d = desktops.value(e.output);
        const int rows = d->rows(), cols = d->columns();
        int &n = next[e.output];
        do {
            e.column = (n / rows) % cols;
            e.row = (n % rows) + (n / (rows * cols)) * rows;
            ++n;
        } while (used.contains(cellKey(e.output, e.column, e.row)));
        used.insert(cellKey(e.output, e.column, e.row));
    }
    selected.intersect(seen);
    for (auto d : std::as_const(desktops))
        d->clampPage();
    redraw();
}
void Shell::saveLayout() {
    layout.setValue("showHidden", hidden);
    layout.sync();
}
void Shell::place(const QStringList &paths, const QString &output, int col, int row) {
    if (!desktops.contains(output) || paths.isEmpty())
        return;
    const auto d = desktops.value(output);
    const int rows = d->rows(), cols = d->columns();
    QSet<QString> busy;
    QHash<QString, QPoint> before;
    for (const auto &e : std::as_const(items)) {
        const auto f = e.info.absoluteFilePath();
        before.insert(f, {e.column, e.row});
        if (e.output == output && (QFileInfo::exists(f) || e.info.isSymLink()) && !paths.contains(f))
            busy.insert(cellKey(output, e.column, e.row));
    }
    QPoint origin = before.value(paths.first(), {0, 0});
    for (const auto &p : paths) {
        if (QFileInfo(p).absolutePath() != folder)
            continue;
        auto off = before.value(p, origin) - origin;
        const int pageStart = (row / rows) * rows, capacity = rows * cols;
        const int first = qBound(0, col + off.x(), cols - 1) * rows + qBound(0, row - pageStart + off.y(), rows - 1);
        int c, r, attempt = 0;
        do {
            const int slot = (first + attempt) % capacity;
            c = slot / rows;
            r = pageStart + slot % rows + (attempt / capacity) * rows;
            ++attempt;
        } while (busy.contains(cellKey(output, c, r)));
        busy.insert(cellKey(output, c, r));
        layout.setValue(fileKey(p), QStringList{output, QString::number(c), QString::number(r)});
    }
    requestLayout();
    scheduleRefresh();
}
void Shell::open(const QString &path) {
    if (path.isEmpty())
        return;
    const QFileInfo f(path);
    if (f.suffix() == "desktop" && f.isFile()) {
        if (!f.isExecutable()) {
            message(ui("Shortcut blocked", "Kısayol açılmadı"), ui("If you trust this file, allow it to run in Dolphin",
                                                                   "Bu dosyaya güveniyorsan Dolphin’de çalıştırma izni verebilirsin"));
            return;
        }
        QProcess::startDetached("/usr/bin/kioclient", {"exec", QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded)});
    } else if (f.isDir())
        QProcess::startDetached("/usr/bin/dolphin", {path});
    else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        message(ui("Could not open file", "Dosya açılamadı"), f.fileName());
}
static void watchJob(KIO::CopyJob *job, Shell *s) {
    QObject::connect(job, &KJob::result, s, [s](KJob *j) {
        if (j->error() && j->error() != KJob::KilledJobError)
            message(ui("File operation failed", "Dosya işlemi tamamlanamadı"), j->errorString());
        s->scheduleRefresh();
    });
}
void Shell::transfer(const QList<QUrl> &urls, const QString &dest, bool move) {
    QList<QUrl> clean;
    for (auto url : urls) {
        if (!url.isLocalFile() || url.toLocalFile().isEmpty())
            continue;
        QFileInfo f(url.toLocalFile());
        if (!f.exists() && !f.isSymLink())
            continue;
        if (f.absoluteFilePath() == dest || (f.isDir() && dest.startsWith(f.absoluteFilePath() + "/")) ||
            (move && f.absolutePath() == dest))
            continue;
        clean << url;
    }
    if (clean.isEmpty() || !QFileInfo(dest).isDir())
        return;
    auto dir = QUrl::fromLocalFile(dest + "/");
    watchJob(move ? KIO::move(clean, dir) : KIO::copy(clean, dir), this);
}
void Shell::trash(const QList<QUrl> &urls) {
    if (!urls.isEmpty())
        watchJob(KIO::trash(urls), this);
}
void Shell::overview() {
    if (chooser && chooser->isVisible()) {
        chooser->advance(1);
        return;
    }
    auto screen = qApp->primaryScreen();
    int desk = 1;
    QProcess monitor;
    monitor.start("hyprctl", {"-j", "monitors"});
    if (monitor.waitForFinished(320)) {
        const auto data = QJsonDocument::fromJson(monitor.readAllStandardOutput()).array();
        for (const auto &entry : data) {
            auto obj = entry.toObject();
            if (!obj["focused"].toBool())
                continue;
            for (auto out : qApp->screens())
                if (out->name() == obj["name"].toString())
                    screen = out;
            desk = obj["activeWorkspace"].toObject()["id"].toInt(1);
            break;
        }
    } else if (monitor.state() != QProcess::NotRunning)
        monitor.kill();
    if (!screen)
        return;
    chooser = new Overview(this, screen, desk);
    chooser->show();
    chooser->setFocus();
    chooser->reload();
}
int main(int argc, char **argv) {
    const auto id = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE");
    if (id.isEmpty() || id.contains('/') || qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        return 2;
    const QString base = qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" + id;
    if (!QDir(base).exists())
        return 2;
    const QString socketName = base + "/masa.sock";
    const bool overviewRequested = argc > 1 && QByteArray(argv[1]) == "--overview";
    const bool refreshRequested = argc > 1 && QByteArray(argv[1]) == "--refresh";
    if (overviewRequested || refreshRequested) {
        QLocalSocket socket;
        socket.connectToServer(socketName);
        if (socket.waitForConnected(350)) {
            socket.write(overviewRequested ? "overview\n" : "refresh\n");
            socket.waitForBytesWritten(500);
            socket.waitForReadyRead(750);
            return 0;
        }
        if (refreshRequested)
            return 1;
    }
    QLockFile lock(base + "/masa.lock");
    if (!lock.tryLock(100))
        return 0;
    qputenv("QT_QPA_PLATFORM", "wayland");
    QApplication app(argc, argv);
    app.setApplicationName("hypr-masa");
    app.setQuitOnLastWindowClosed(false);
    QThreadPool::globalInstance()->setMaxThreadCount(2);
    if (QFileInfo(QDir::homePath() + "/.local/share/icons/Aurora/index.theme").exists())
        QIcon::setThemeName("Aurora");
    else
        QIcon::setThemeName("breeze-dark");
    QIcon::setFallbackThemeName("breeze");
    Shell shell;
    if (!shell.start(socketName))
        return 3;
    if (overviewRequested)
        QTimer::singleShot(130, &shell, [&] { shell.overview(); });
    return app.exec();
}
