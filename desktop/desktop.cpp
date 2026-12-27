#include "masa.h"
#include <QClipboard>
#include <QDrag>
#include <QDropEvent>
#include <QFile>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QTextLayout>
#include <QWheelEvent>
#include <algorithm>
static const QColor accent(132, 182, 255);
static const char cutType[] = "application/x-kde-cutselection";
static void label(QPainter &p, QRect r, QString text) {
    p.setFont(uiFont(13, QFont::Medium));
    text.replace('\n', ' ').replace('\r', ' ');
    QTextLayout layout(text, p.font());
    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(opt);
    layout.beginLayout();
    auto line = layout.createLine();
    if (!line.isValid()) {
        layout.endLayout();
        return;
    }
    line.setLineWidth(r.width());
    int split = line.textLength();
    layout.endLayout();
    QStringList lines{text.left(split).trimmed()};
    if (split < text.size())
        lines << p.fontMetrics().elidedText(text.mid(split).trimmed(), Qt::ElideMiddle, r.width());
    r.setHeight(18);
    for (auto &str : lines) {
        p.setPen(QColor(0, 0, 0, 200));
        for (auto offset : {QPoint(0, 1), QPoint(1, 1), QPoint(-1, 1), QPoint(0, -1)})
            p.drawText(r.translated(offset), Qt::AlignCenter, str);
        p.setPen(Qt::white);
        p.drawText(r, Qt::AlignCenter, str);
        r.translate(0, 17);
    }
}
Desktop::Desktop(Shell *owner, QScreen *scr) : output(scr->name()), s(owner) {
    setupLayer(this, scr, "masa-desktop", Layer::LayerBottom, Layer::KeyboardInteractivityOnDemand);
    setAcceptDrops(true);
}
int Desktop::columns() const {
    return qMax(1, (width() - 2 * LEFT) / CELL_W);
}
int Desktop::rows() const {
    return qMax(1, (height() - TOP - 14) / CELL_H);
}
int Desktop::lastPage() const {
    int last = 0;
    for (const auto &e : std::as_const(s->items))
        if (e.output == output)
            last = qMax(last, e.row / rows());
    return last;
}
void Desktop::clampPage() {
    page = qBound(0, page, lastPage());
}
QRect Desktop::cell(const Entry &e) const {
    if (e.output != output || e.row / rows() != page)
        return {};
    return QRect(LEFT + e.column * CELL_W, TOP + (e.row % rows()) * CELL_H, CELL_W, CELL_H).adjusted(3, 2, -3, -2);
}
QString Desktop::atPoint(QPoint p) const {
    for (const auto &e : std::as_const(s->items))
        if (cell(e).contains(p))
            return e.info.absoluteFilePath();
    return {};
}
void Desktop::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setCompositionMode(QPainter::CompositionMode_Source);
    p.fillRect(rect(), Qt::transparent);
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    p.setRenderHint(QPainter::Antialiasing);
    for (auto &e : std::as_const(s->items)) {
        const QRect box = cell(e);
        if (box.isEmpty())
            continue;
        const QString path = e.info.absoluteFilePath();
        bool sel = s->selected.contains(path), over = hover == path || folderTarget == path;
        if (sel || over) {
            p.setPen(sel || folderTarget == path ? QPen(accent, 1) : QPen(QColor(255, 255, 255, 95)));
            p.setBrush(sel ? QColor(77, 133, 227, 130) : QColor(197, 215, 255, 54));
            p.drawRoundedRect(box, 8, 8);
        }
        const QRect icon(box.center().x() - 31, box.top() + 4, 64, 64);
        p.setOpacity(e.info.isHidden() ? 0.65 : 1.0);
        e.icon.paint(&p, icon);
        if (e.info.isSymLink())
            QIcon::fromTheme("emblem-symbolic-link").paint(&p, QRect(icon.bottomLeft() - QPoint(0, 17), QSize(18, 18)));
        label(p, box.adjusted(3, 69, -3, -2), e.name);
        p.setOpacity(1);
    }
    if (band) {
        QRect b = QRect(start, end).normalized();
        p.setBrush(QColor(74, 145, 255, 63));
        p.setPen(QPen(accent, 1));
        const auto radius = qBound(0., qMin(b.width(), b.height()) * .22, 12.);
        p.drawRoundedRect(QRectF(b).adjusted(.5, .5, -.5, -.5), radius, radius);
    }
    int last = lastPage();
    if (last) {
        QRect b(width() - 114, height() - 47, 96, 31);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(19, 25, 45, 192));
        p.drawRoundedRect(b, 15, 15);
        p.setFont(uiFont(14));
        p.setPen(Qt::white);
        p.drawText(b, Qt::AlignCenter, QString("%1 / %2").arg(page + 1).arg(last + 1));
    }
}
void Desktop::startSelect(QPoint point, Qt::KeyboardModifiers mods) {
    start = end = point;
    pressed = atPoint(point);
    down = true;
    band = collapse = false;
    previous = s->selected;
    add = mods & (Qt::ControlModifier | Qt::ShiftModifier);
    if (pressed.isEmpty()) {
        if (!add)
            s->setSelection({});
        return;
    }
    cursorFile = pressed;
    if (add) {
        auto now = previous;
        if (now.contains(pressed) && (mods & Qt::ControlModifier))
            now.remove(pressed);
        else
            now.insert(pressed);
        s->setSelection(now);
    } else if (previous.contains(pressed))
        collapse = true;
    else
        s->setSelection({pressed});
}
void Desktop::mousePressEvent(QMouseEvent *e) {
    const auto pt = e->position().toPoint();
    setFocus(Qt::MouseFocusReason);
    if (e->button() == Qt::RightButton) {
        down = band = false;
        auto file = atPoint(pt);
        if (file.isEmpty())
            s->setSelection({});
        else if (!s->selected.contains(file))
            s->setSelection({file});
        menu(pt, file);
        return;
    }
    if (e->button() == Qt::LeftButton)
        startSelect(pt, e->modifiers());
}
void Desktop::mouseMoveEvent(QMouseEvent *e) {
    const auto pos = e->position().toPoint();
    if (!down || !(e->buttons() & Qt::LeftButton)) {
        auto file = atPoint(pos);
        if (file != hover) {
            hover = file;
            update();
        }
        return;
    }
    if (!band && (pos - start).manhattanLength() < QApplication::startDragDistance())
        return;
    if (!pressed.isEmpty()) {
        down = false;
        collapse = false;
        if (s->selected.contains(pressed))
            dragSelection(pressed);
        return;
    }
    end = pos;
    band = true;
    QRect selection = QRect(start, end).normalized();
    QSet<QString> now = add ? previous : QSet<QString>{};
    for (const auto &f : std::as_const(s->items)) {
        auto b = cell(f);
        if (b.isEmpty() || !selection.intersects(b.adjusted(13, 5, -13, -9)))
            continue;
        const auto path = f.info.absoluteFilePath();
        if (add && previous.contains(path) && (e->modifiers() & Qt::ControlModifier))
            now.remove(path);
        else
            now.insert(path);
    }
    s->setSelection(now);
    update();
}
void Desktop::mouseDoubleClickEvent(QMouseEvent *e) {
    down = band = collapse = false;
    if (e->button() == Qt::LeftButton)
        s->open(atPoint(e->position().toPoint()));
}
void Desktop::mouseReleaseEvent(QMouseEvent *e) {
    if (e->button() != Qt::LeftButton)
        return;
    if (down && collapse && !band)
        s->setSelection({pressed});
    down = band = collapse = false;
    pressed.clear();
    update();
}
void Desktop::leaveEvent(QEvent *) {
    hover.clear();
    update();
}
void Desktop::resizeEvent(QResizeEvent *) {
    s->scheduleRefresh();
}
void Desktop::wheelEvent(QWheelEvent *e) {
    if (!lastPage())
        return;
    page += e->angleDelta().y() > 0 ? -1 : 1;
    clampPage();
    hover.clear();
    update();
}
void Desktop::clipboardCopy(bool cut) {
    if (s->selected.isEmpty())
        return;
    auto data = new QMimeData;
    data->setUrls(s->selectionUrls());
    data->setData(cutType, cut ? "1" : "0");
    QApplication::clipboard()->setMimeData(data);
}
void Desktop::paste(const QString &dest) {
    auto m = QApplication::clipboard()->mimeData();
    if (m && m->hasUrls())
        s->transfer(m->urls(), dest, m->data(cutType) == "1");
}
static bool validName(const QString &name) {
    return !name.trimmed().isEmpty() && name != "." && name != ".." && !name.contains('/') && !name.contains(QChar::Null);
}
static QString askName(QScreen *screen, const QString &title, const QString &label, const QString &initial, const QString &confirm) {
    QInputDialog dialog;
    dialog.setScreen(screen);
    dialog.setWindowTitle(title);
    dialog.setLabelText(label);
    dialog.setTextValue(initial);
    dialog.setOkButtonText(confirm);
    dialog.setCancelButtonText(ui("Cancel", "İptal"));
    focusDialog(&dialog);
    if (dialog.exec() != QDialog::Accepted)
        return {};
    return dialog.textValue();
}
void Desktop::create(bool dir, QPoint p) {
    const auto name = askName(screen(), dir ? ui("New folder", "Yeni klasör") : ui("New file", "Yeni dosya"), ui("Name", "Ad"),
                              dir ? ui("New folder", "Yeni klasör") : ui("New file.txt", "Yeni dosya.txt"), ui("Create", "Oluştur"));
    if (name.isNull())
        return;
    if (!validName(name)) {
        message(ui("Invalid name", "Geçersiz ad"), name);
        return;
    }
    auto path = QDir(s->folder).filePath(name);
    QFile f(path);
    if (dir ? !QDir(s->folder).mkdir(name) : !f.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        message(ui("Could not create item", "Oluşturulamadı"), dir ? name : f.errorString());
        return;
    }
    if (f.isOpen())
        f.close();
    s->place({path}, output, (p.x() - LEFT) / CELL_W, page * rows() + qBound(0, (p.y() - TOP) / CELL_H, rows() - 1));
    s->setSelection({path});
    cursorFile = path;
}
void Desktop::renameFile(const QString &file) {
    if (file.isEmpty())
        return;
    auto base = QFileInfo(file).fileName();
    auto name = askName(screen(), ui("Rename", "Yeniden adlandır"), ui("New name", "Yeni ad"), base, ui("Rename", "Yeniden adlandır"));
    if (name.isNull() || name == base)
        return;
    if (!validName(name)) {
        message(ui("Invalid name", "Geçersiz ad"), name);
        return;
    }
    auto dest = QDir(s->folder).filePath(name);
    QFileInfo destInfo(dest);
    if (destInfo.exists() || destInfo.isSymLink() || !QDir().rename(file, dest)) {
        message(ui("Could not rename item", "Ad değiştirilemedi"), name);
        return;
    }
    for (const auto &f : std::as_const(s->items))
        if (f.info.absoluteFilePath() == file) {
            s->place({dest}, f.output, f.column, f.row);
            break;
        }
    s->setSelection({dest});
    cursorFile = dest;
    s->scheduleRefresh();
}
void Desktop::removeSelection() {
    auto urls = s->selectionUrls();
    if (urls.isEmpty())
        return;
    const auto title = ui("Move to Trash", "Çöp kutusuna taşı");
    QMessageBox confirm(QMessageBox::Question, title,
                        ui("Move the selected items to Trash (%1)?", "Seçilen %1 öğe çöp kutusuna taşınsın mı?").arg(urls.size()),
                        QMessageBox::Yes | QMessageBox::Cancel);
    confirm.setScreen(screen());
    confirm.button(QMessageBox::Yes)->setText(ui("Move", "Taşı"));
    confirm.button(QMessageBox::Cancel)->setText(ui("Cancel", "İptal"));
    confirm.setDefaultButton(QMessageBox::Cancel);
    focusDialog(&confirm);
    if (confirm.exec() == QMessageBox::Yes)
        s->trash(urls);
}
void Desktop::menu(QPoint p, QString file) {
    QMenu m(this);
    m.setAttribute(Qt::WA_TranslucentBackground);
    m.setStyleSheet("QMenu{background:#202634;color:#f0f3ff;border:1px solid "
                    "#48526b;border-radius:10px;padding:6px;font-size:14px;}QMenu::item{padding:7px 28px 7px "
                    "30px;border-radius:5px;}QMenu::item:selected{background:#39557e;}QMenu::item:disabled{color:#8491ac;}QMenu::"
                    "separator{height:1px;margin:5px;background:#394257;}");
    auto action = [&](QString icon, QString name, auto fn) { return m.addAction(QIcon::fromTheme(icon), name, this, fn); };
    if (!file.isEmpty()) {
        action("document-open", ui("Open", "Aç"), [=, this] { s->open(file); });
        if (s->selected.size() == 1)
            action("edit-rename", ui("Rename", "Yeniden adlandır"), [=, this] { renameFile(file); });
        m.addSeparator();
        action("edit-cut", ui("Cut", "Kes"), [this] { clipboardCopy(true); });
        action("edit-copy", ui("Copy", "Kopyala"), [this] { clipboardCopy(false); });
        action("user-trash", ui("Move to Trash", "Çöp kutusuna taşı"), [this] { removeSelection(); });
    } else {
        action("folder-new", ui("New folder", "Yeni klasör"), [=, this] { create(true, p); });
        action("document-new", ui("New text file", "Yeni metin dosyası"), [=, this] { create(false, p); });
        action("application-x-executable", ui("Add application…", "Program ekle…"), [=, this] { addApplication(p); });
        action("system-file-manager", ui("Open in Dolphin", "Dolphin’de aç"), [this] { s->open(s->folder); });
    }
    if (file.isEmpty() || QFileInfo(file).isDir()) {
        auto a = action("edit-paste", ui("Paste", "Yapıştır"), [=, this] { paste(file.isEmpty() ? s->folder : file); });
        auto md = QApplication::clipboard()->mimeData();
        a->setEnabled(md && md->hasUrls());
    }
    m.addSeparator();
    action("view-refresh", ui("Refresh", "Yenile"), [this] { s->refresh(); });
    auto a = action("view-hidden", ui("Show hidden files", "Gizli dosyaları göster"), [this] {
        s->hidden = !s->hidden;
        s->requestLayout();
        s->refresh();
    });
    a->setCheckable(true);
    a->setChecked(s->hidden);
    if (file.isEmpty()) {
        m.addSeparator();
        action("preferences-desktop-locale", ui("Türkçeye geç", "Switch to English"), [this] { s->setLanguage(!inTurkish()); });
    }
    m.exec(mapToGlobal(p));
}
void Desktop::chooseDirection(int dx, int dy) {
    QPoint origin;
    bool found = false;
    for (const auto &e : std::as_const(s->items))
        if (!cell(e).isEmpty() && e.info.absoluteFilePath() == cursorFile) {
            origin = cell(e).center();
            found = true;
            break;
        }
    int best = INT_MAX;
    QString path;
    for (const auto &e : std::as_const(s->items)) {
        auto box = cell(e);
        if (box.isEmpty())
            continue;
        auto off = box.center() - origin;
        int primary = off.x() * dx + off.y() * dy, cross = qAbs(off.x() * dy - off.y() * dx);
        if (found && primary <= 0)
            continue;
        int score = found ? primary + cross * 3 : off.manhattanLength();
        if (score < best) {
            best = score;
            path = e.info.absoluteFilePath();
        }
    }
    if (!path.isEmpty()) {
        cursorFile = path;
        s->setSelection({path});
    }
}
void Desktop::keyPressEvent(QKeyEvent *e) {
    const bool ctrl = e->modifiers() & Qt::ControlModifier;
    if (e->matches(QKeySequence::Copy))
        clipboardCopy(false);
    else if (e->matches(QKeySequence::Cut))
        clipboardCopy(true);
    else if (e->matches(QKeySequence::Paste))
        paste(s->folder);
    else if (e->matches(QKeySequence::SelectAll)) {
        QSet<QString> now;
        for (const auto &f : std::as_const(s->items))
            if (!cell(f).isEmpty())
                now.insert(f.info.absoluteFilePath());
        s->setSelection(now);
    } else if (ctrl && e->key() == Qt::Key_H) {
        s->hidden = !s->hidden;
        s->requestLayout();
        s->refresh();
    } else if (ctrl && e->key() == Qt::Key_N && (e->modifiers() & Qt::ShiftModifier))
        create(true, {LEFT, TOP});
    else
        switch (e->key()) {
        case Qt::Key_F2:
            if (s->selected.size() == 1)
                renameFile(*s->selected.begin());
            break;
        case Qt::Key_F5:
            s->refresh();
            break;
        case Qt::Key_Delete:
            removeSelection();
            break;
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if (s->selected.size() == 1)
                s->open(*s->selected.begin());
            break;
        case Qt::Key_Escape:
            down = band = collapse = false;
            s->setSelection({});
            update();
            break;
        case Qt::Key_Right:
            chooseDirection(1, 0);
            break;
        case Qt::Key_Left:
            chooseDirection(-1, 0);
            break;
        case Qt::Key_Up:
            chooseDirection(0, -1);
            break;
        case Qt::Key_Down:
            chooseDirection(0, 1);
            break;
        default:
            QWidget::keyPressEvent(e);
            break;
        }
}
void Desktop::dragSelection(const QString &file) {
    auto list = s->selectionUrls();
    if (list.isEmpty())
        return;
    list.removeAll(QUrl::fromLocalFile(file));
    list.prepend(QUrl::fromLocalFile(file));
    auto drag = new QDrag(this);
    auto md = new QMimeData;
    md->setUrls(list);
    drag->setMimeData(md);
    QPixmap pic(76, 72);
    pic.fill(Qt::transparent);
    QPainter p(&pic);
    p.setRenderHint(QPainter::Antialiasing);
    for (auto &e : std::as_const(s->items))
        if (e.info.absoluteFilePath() == file)
            e.icon.paint(&p, QRect(0, 4, 64, 64));
    if (list.size() > 1) {
        p.setBrush(QColor("#4072db"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(46, 0, 28, 28);
        p.setPen(Qt::white);
        p.setFont(uiFont(13, QFont::Bold));
        p.drawText(QRect(46, 0, 28, 28), Qt::AlignCenter, QString::number(list.size()));
    }
    p.end();
    drag->setPixmap(pic);
    drag->setHotSpot({32, 33});
    s->dragging = true;
    drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
    s->dragging = false;
    s->scheduleRefresh();
    hover.clear();
    update();
}
static Qt::DropAction dropActionFor(QDropEvent *e) {
    const bool move =
        dynamic_cast<Desktop *>(e->source()) ? !(e->modifiers() & Qt::ControlModifier) : bool(e->modifiers() & Qt::ShiftModifier);
    if (move && (e->possibleActions() & Qt::MoveAction))
        return Qt::MoveAction;
    if (e->possibleActions() & Qt::CopyAction)
        return Qt::CopyAction;
    return Qt::IgnoreAction;
}
void Desktop::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() && dropActionFor(e) != Qt::IgnoreAction) {
        e->setDropAction(dropActionFor(e));
        e->accept();
    }
}
void Desktop::dragMoveEvent(QDragMoveEvent *e) {
    auto f = atPoint(e->position().toPoint());
    const bool trash = dynamic_cast<Desktop *>(e->source()) && f == QDir(s->folder).filePath("betterland-trash.desktop");
    if ((!trash && !QFileInfo(f).isDir()) || (dynamic_cast<Desktop *>(e->source()) && s->selected.contains(f)))
        f.clear();
    if (folderTarget != f) {
        folderTarget = f;
        update();
    }
    e->setDropAction(dropActionFor(e));
    e->accept();
}
void Desktop::dragLeaveEvent(QDragLeaveEvent *) {
    folderTarget.clear();
    update();
}
void Desktop::dropEvent(QDropEvent *e) {
    auto p = e->position().toPoint();
    auto dest = atPoint(p);
    const bool local = dynamic_cast<Desktop *>(e->source()) != nullptr;
    if (local && dest == QDir(s->folder).filePath("betterland-trash.desktop") && !s->selected.contains(dest)) {
        folderTarget.clear();
        update();
        e->setDropAction(Qt::MoveAction);
        e->accept();
        QTimer::singleShot(0, this, [this] { removeSelection(); });
        return;
    }
    if (!QFileInfo(dest).isDir() || (local && s->selected.contains(dest)))
        dest = s->folder;
    folderTarget.clear();
    update();
    const auto act = dropActionFor(e);
    if (act == Qt::IgnoreAction)
        return;
    const auto urls = e->mimeData()->urls();
    if (local && dest == s->folder && act == Qt::MoveAction) {
        QStringList paths;
        for (const auto &url : urls)
            if (s->selected.contains(url.toLocalFile()))
                paths << url.toLocalFile();
        s->place(paths, output, (p.x() - LEFT) / CELL_W, page * rows() + qBound(0, (p.y() - TOP) / CELL_H, rows() - 1));
    } else
        s->transfer(urls, dest, act == Qt::MoveAction);
    e->setDropAction(act);
    e->accept();
}
