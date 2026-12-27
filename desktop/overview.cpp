#include "masa.h"
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainterPath>
#include <QProcess>
#include <QRegularExpression>
#include <QWheelEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

static QIcon appIcon(QString name) {
    static const QHash<QString, QString> alias{{"chatgpt", "chatgpt"},
                                               {"google-chrome", "google-chrome"},
                                               {"kitty", "kitty"},
                                               {"org.kde.dolphin", "system-file-manager"},
                                               {"firefox", "firefox"}};
    QString lower = name.toLower();
    QString id = alias.value(lower, lower.section('.', -1));
    for (const QString &icon : {name, lower, id})
        if (!icon.contains('/') && !icon.isEmpty() && QIcon::hasThemeIcon(icon))
            return QIcon::fromTheme(icon);
    return QIcon::fromTheme("window", QIcon::fromTheme("application-x-executable"));
}
Overview::Overview(Shell *owner, QScreen *scr, int workspace) : s(owner), output(scr->name()), desk(workspace) {
    setAttribute(Qt::WA_DeleteOnClose);
    setupLayer(this, scr, "masa-overview", Layer::LayerOverlay, Layer::KeyboardInteractivityExclusive);
    watchEvents();
}
void Overview::watchEvents() {
    eventsTimer.setSingleShot(true);
    connect(&eventsTimer, &QTimer::timeout, this, [this] { reload(); });
    connect(&events, &QLocalSocket::readyRead, this, [this] {
        while (events.canReadLine()) {
            auto event = events.readLine().split('>').first();
            if (event == "openwindow" || event == "closewindow" || event == "movewindow" || event == "minimized" ||
                event == "workspace" || event == "changefloatingmode")
                eventsTimer.start(110);
        }
    });
    events.connectToServer(qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") +
                           "/.socket2.sock");
}
void Overview::reload() {
    if (closing)
        return;
    if (pending) {
        eventsTimer.start(160);
        return;
    }
    pending = true;
    auto proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc](int, QProcess::ExitStatus) {
        auto doc = QJsonDocument::fromJson(proc->readAllStandardOutput());
        proc->deleteLater();
        pending = false;
        loading = false;
        if (closing)
            return;
        if (!doc.isArray()) {
            error = ui("Could not read windows", "Pencereler okunamadı");
            update();
            return;
        }
        error.clear();
        QHash<QString, QImage> cache;
        QString chosen;
        if (index >= 0 && index < shown.size())
            chosen = windows[shown[index]].stable;
        for (const auto &w : std::as_const(windows))
            if (!w.image.isNull())
                cache.insert(w.stable, w.image);
        occupied.clear();
        windows.clear();
        static const QRegularExpression valid("^[0-9a-fA-F]{1,16}$");
        for (const auto &v : doc.array()) {
            auto o = v.toObject();
            Card card;
            card.minimized = o["minimized"].toBool();
            if (!o["mapped"].toBool() || (!card.minimized && o["hidden"].toBool()))
                continue;
            card.stable = o["stableId"].toString();
            if (!valid.match(card.stable).hasMatch())
                continue;
            card.app = o["class"].toString();
            card.title = o["title"].toString().simplified();
            if (card.title.isEmpty())
                card.title = card.app.isEmpty() ? ui("Window", "Pencere") : card.app;
            card.desk = card.minimized ? o["restoreWorkspace"].toString() : o["workspace"].toObject()["name"].toString();
            if (card.desk.toInt() > 0)
                occupied.insert(card.desk.toInt());
            card.protectedContent = o["noScreenShare"].toBool();
            card.floating = o["floating"].toBool();
            card.transparent = o["masaTransparent"].toBool();
            card.rank = o["focusHistoryID"].toInt(-1);
            if (card.rank < 0)
                card.rank = INT_MAX;
            card.handle = quint32(o["address"].toString().toULongLong(nullptr, 16));
            card.icon = appIcon(card.app);
            if (!card.protectedContent)
                card.image = cache.value(card.stable);
            windows << card;
        }
        std::stable_sort(windows.begin(), windows.end(), [](const Card &a, const Card &b) { return a.rank < b.rank; });
        filter();
        for (int n = 0; n < shown.size(); ++n)
            if (windows[shown[n]].stable == chosen) {
                select(n);
                break;
            }
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            pending = loading = false;
            error = ui("Could not start hyprctl", "hyprctl başlatılamadı");
            proc->deleteLater();
            update();
        }
    });
    proc->start("hyprctl", {"-j", "clients"});
    QTimer::singleShot(1800, proc, [proc] {
        if (proc->state() != QProcess::NotRunning)
            proc->kill();
    });
}
void Overview::filter() {
    shown.clear();
    index = 0;
    hover = -1;
    for (int i = 0; i < windows.size(); i++) {
        const auto &w = windows[i];
        if (search.isEmpty() || w.title.contains(search, Qt::CaseInsensitive) || w.app.contains(search, Qt::CaseInsensitive))
            shown << i;
    }
    arrange();
    update();
}
void Overview::requestPreviews() {
    for (int n : std::as_const(shown)) {
        const auto &w = windows[n];
        if (w.box.isEmpty() || !w.image.isNull() || w.protectedContent || !w.handle || requested.contains(w.stable))
            continue;
        requested.insert(w.stable);
        auto task = new QFutureWatcher<QImage>(this);
        connect(task, &QFutureWatcher<QImage>::finished, this, [this, task, id = w.stable] {
            auto img = task->result();
            task->deleteLater();
            if (img.isNull())
                return;
            for (auto &w : windows)
                if (w.stable == id && !w.protectedContent) {
                    w.image = img;
                    update(w.box);
                    return;
                }
        });
        task->setFuture(QtConcurrent::run([handle = w.handle] { return preview(handle); }));
    }
}
void Overview::arrange() {
    for (auto &w : windows)
        w.box = {};
    const int step = qMin(54, (width() - 96) / 10), dy = height() < 600 ? 14 : 34;
    for (int i = 0; i < 10; ++i)
        desks[i] = QRect((width() - step * 10) / 2 + i * step, dy, step - 6, 36);
    closeButton = QRect(width() - 60, dy, 36, 36);
    int areaW = qMax(190, qMin(1410, width() - 90)), areaH = qMax(118, height() - dy - 178);
    columns = qMin(qMax(1, areaW / 318), qMin(4, qMax(1, int(shown.size()))));
    int maxRows = qBound(1, areaH / 202, 3);
    if (shown.size() == 4 && columns == 3 && maxRows >= 2)
        columns = 2;
    pageSize = maxRows * columns;
    int start = (index / pageSize) * pageSize, num = qMin(pageSize, int(shown.size()) - start);
    if (num <= 0)
        return;
    int rows = (num + columns - 1) / columns;
    const int gap = 20;
    int cw = qMin(num <= 2 ? 590 : 470, (areaW - (columns - 1) * gap) / columns),
        ch = qMin(int(cw * .66) + 22, (areaH - (rows - 1) * gap) / rows);
    int top = dy + 119 + (areaH - rows * ch - (rows - 1) * gap) / 2;
    for (int i = 0; i < num; ++i) {
        int row = i / columns, col = i % columns, perRow = qMin(columns, num - row * columns);
        windows[shown[start + i]].box =
            QRect((width() - perRow * cw - (perRow - 1) * gap) / 2 + col * (cw + gap), top + row * (ch + gap), cw, ch);
    }
    requestPreviews();
}
void Overview::resizeEvent(QResizeEvent *) {
    arrange();
}
void Overview::select(int i) {
    if (shown.isEmpty())
        return;
    int last = index;
    index = (i % shown.size() + shown.size()) % shown.size();
    if (last / pageSize != index / pageSize)
        arrange();
    update();
}
void Overview::advance(int step) {
    select(index + step);
}
void Overview::dismiss(const QString &cmd) {
    if (closing)
        return;
    closing = true;
    close();
    if (!cmd.isEmpty())
        QTimer::singleShot(65, qApp, [cmd] { dispatch(cmd); });
}
void Overview::activate(int i) {
    if (i < 0 || i >= shown.size())
        return;
    dismiss(QString("hl.dsp.focus({window=\"stableid:%1\"})").arg(windows[shown[i]].stable));
}
int Overview::findCard(QPoint p) const {
    for (int i = 0; i < shown.size(); ++i)
        if (windows[shown[i]].box.contains(p))
            return i;
    return -1;
}
void Overview::mousePressEvent(QMouseEvent *e) {
    const auto point = e->position().toPoint();
    if (e->button() == Qt::LeftButton) {
        for (int i = 0; i < 10; ++i)
            if (desks[i].contains(point)) {
                dismiss(QString("hl.dsp.focus({workspace=%1})").arg(i + 1));
                return;
            }
        int hit = findCard(point);
        if (hit >= 0) {
            activate(hit);
            return;
        }
    }
    dismiss();
}
void Overview::mouseMoveEvent(QMouseEvent *e) {
    auto pos = e->position().toPoint();
    int h = findCard(pos);
    bool hot = h >= 0 || closeButton.contains(pos);
    for (auto &d : desks)
        hot |= d.contains(pos);
    setCursor(hot ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (h != hover) {
        hover = h;
        if (h >= 0)
            select(h);
        update();
    }
}
void Overview::wheelEvent(QWheelEvent *e) {
    int dy = e->angleDelta().y();
    if (dy)
        advance(dy > 0 ? -1 : 1);
}
bool Overview::event(QEvent *e) {
    if (e->type() == QEvent::KeyPress) {
        auto k = static_cast<QKeyEvent *>(e);
        if (k->key() == Qt::Key_Tab || k->key() == Qt::Key_Backtab) {
            advance(k->key() == Qt::Key_Backtab || (k->modifiers() & Qt::ShiftModifier) ? -1 : 1);
            return true;
        }
    }
    return QWidget::event(e);
}
void Overview::keyPressEvent(QKeyEvent *e) {
    switch (e->key()) {
    case Qt::Key_Escape:
        dismiss();
        return;
    case Qt::Key_Left:
        advance(-1);
        return;
    case Qt::Key_Right:
        advance(1);
        return;
    case Qt::Key_Up:
        advance(-columns);
        return;
    case Qt::Key_Down:
        advance(columns);
        return;
    case Qt::Key_PageUp:
        advance(-pageSize);
        return;
    case Qt::Key_PageDown:
        advance(pageSize);
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        activate(index);
        return;
    case Qt::Key_Backspace:
        search.chop(1);
        filter();
        return;
    default:
        if (!(e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier)) && search.size() < 70 &&
            !e->text().isEmpty() && e->text()[0].isPrint()) {
            search += e->text();
            filter();
        }
        return;
    }
}
static void box(QPainter &p, QRect r, double radius, QColor fill, QColor border = Qt::transparent, int stroke = 1) {
    p.setPen(QPen(border, stroke));
    p.setBrush(fill);
    p.drawRoundedRect(r, radius, radius);
}
static void caption(QPainter &p, QRect r, QString text, int size, QColor color, Qt::Alignment alignment = Qt::AlignCenter,
                    QFont::Weight weight = QFont::Normal) {
    p.setFont(uiFont(size, weight));
    p.setPen(color);
    p.drawText(r, alignment, p.fontMetrics().elidedText(text, Qt::ElideRight, r.width()));
}
void Overview::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    QLinearGradient sky(0, 0, width() / 2, height());
    sky.setColorAt(0, QColor(13, 21, 41, 236));
    sky.setColorAt(1, QColor(13, 13, 32, 242));
    p.fillRect(rect(), sky);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    QColor muted("#b0bed7"), white("#f1f5ff"), light("#99c4ff");
    const auto left = Qt::AlignVCenter | Qt::AlignLeft;
    for (int i = 0; i < 10; ++i) {
        auto r = desks[i];
        bool active = i + 1 == desk;
        box(p, r, 10, active ? QColor("#9bc7ff") : QColor(176, 199, 255, 22), active ? light : QColor(201, 216, 255, 24));
        caption(p, r.translated(0, -1), QString::number((i + 1) % 10), 15, active ? QColor("#0b1c39") : white, Qt::AlignCenter,
                QFont::DemiBold);
        if (occupied.contains(i + 1)) {
            p.setPen(Qt::NoPen);
            p.setBrush(active ? QColor("#173464") : light);
            p.drawEllipse(QPoint(r.center().x(), r.bottom() - 4), 2, 2);
        }
    }
    box(p, closeButton, 18, QColor(243, 247, 255, 20));
    auto c = closeButton.center();
    p.setPen(QPen(white, 1.8, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c + QPoint(-5, -5), c + QPoint(5, 5));
    p.drawLine(c + QPoint(-5, 5), c + QPoint(5, -5));
    int y = desks[0].bottom() + 20;
    caption(p, QRect(18, y, width() - 36, 41),
            search.isEmpty() ? ui("Windows  ·  %1", "Pencereler  ·  %1").arg(shown.size()) : ui("Search   %1", "Ara   %1").arg(search),
            24, white, Qt::AlignCenter, QFont::DemiBold);
    if (shown.isEmpty())
        caption(p, rect(),
                !error.isEmpty()   ? error
                : loading          ? ui("Loading windows…", "Pencereler yükleniyor…")
                : search.isEmpty() ? ui("No open windows", "Açık pencere yok")
                                   : ui("No matching windows", "Eşleşen pencere yok"),
                18, muted);
    for (int n = 0; n < shown.size(); ++n) {
        const auto &w = windows[shown[n]];
        const auto r = w.box;
        if (r.isEmpty())
            continue;
        const bool active = index == n;
        if (active)
            box(p, r.adjusted(-5, -5, 5, 5), 20, QColor(82, 150, 246, 44));
        box(p, r, 16, active ? QColor("#253652") : QColor("#1c2539"), active ? light : QColor(170, 193, 237, 57), active ? 2 : 1);
        auto img = r.adjusted(9, 9, -9, -60);
        box(p, img, 10, QColor("#101726"));
        if (!w.image.isNull()) {
            auto size = w.image.size().scaled(img.size(), Qt::KeepAspectRatio);
            QRect area(QPoint(), size);
            area.moveCenter(img.center());
            QPainterPath clip;
            clip.addRoundedRect(img, 10, 10);
            p.save();
            p.setClipPath(clip);
            p.drawImage(area, w.image);
            p.restore();
        } else {
            int side = qMin(70, img.height() - 14);
            QRect icon(0, 0, side, side);
            icon.moveCenter(img.center());
            w.icon.paint(&p, icon);
        }
        auto row = r.adjusted(15, r.height() - 52, -15, -8);
        w.icon.paint(&p, QRect(row.x(), row.center().y() - 16, 32, 32));
        auto name = row.adjusted(43, 0, 0, -22);
        caption(p, name, w.title, 15, white, left, QFont::DemiBold);
        QString state = w.minimized     ? ui("Minimized", "Küçültüldü")
                        : w.transparent ? ui("Transparent", "Şeffaf")
                        : w.floating    ? ui("Floating", "Yüzen")
                                        : ui("Tiled", "Döşeli");
        caption(p, name.translated(0, 21), ui("Workspace %1   ·   %2", "Masaüstü %1   ·   %2").arg(w.desk, state), 13,
                w.minimized ? QColor("#bcafff") : muted, left);
        if (w.minimized) {
            QRect tag(img.x() + 10, img.y() + 10, 106, 26);
            box(p, tag, 8, QColor("#42356f"));
            caption(p, tag, ui("Minimized", "Küçültüldü"), 13, white, Qt::AlignCenter, QFont::Medium);
        }
    }
    QString footer = ui("Type to search      Tab  Browse      Enter  Open      Esc  Close",
                        "Yazarak ara      Tab  Gezin      Enter  Aç      Esc  Kapat");
    if (shown.size() > pageSize)
        footer += QString("        %1 / %2").arg(index / pageSize + 1).arg((shown.size() + pageSize - 1) / pageSize);
    caption(p, QRect(12, height() - 47, width() - 24, 26), footer, 14, muted);
}
