#include <QApplication>
#include <QAbstractScrollArea>
#include <QActionGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDir>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineF>
#include <QListWidget>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QNativeGestureEvent>
#include <QMenuBar>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QPdfDocument>
#include <QPdfWriter>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QScopedValueRollback>
#include <QSettings>
#include <QSignalBlocker>
#include <QShortcut>
#include <QSpinBox>
#include <QStatusBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QTabWidget>
#include <QTabBar>
#include <QTimer>
#include <QTouchEvent>
#include <QToolBar>
#include <QToolButton>
#include <QStyle>
#include <QVersionNumber>
#include <QVBoxLayout>
#include <QWidget>
#include <QWheelEvent>
#include <QtMath>
#include <cmath>
#include <functional>
#include "setlists.h"
#ifdef SUPERSHEETS_ENABLE_PEER_SYNC
#include "peer_sync.h"
#endif

struct Stroke { QColor color; QVector<QPointF> points; double width=0.003; QVector<qreal> pressures; };

static QPainterPath inkPath(const QVector<QPointF> &points, const QRectF &rect) {
    QPainterPath path;
    if (points.isEmpty()) return path;
    auto map = [&rect](const QPointF &p) { return rect.topLeft()+QPointF(p.x()*rect.width(),p.y()*rect.height()); };
    path.moveTo(map(points.first()));
    if (points.size()==2) { path.lineTo(map(points.last())); return path; }
    for (int i=1; i+1<points.size(); ++i) {
        const QPointF next=(points[i]+points[i+1])/2;
        path.quadTo(map(points[i]),map(next));
    }
    if (points.size()>1) path.lineTo(map(points.last()));
    return path;
}

static QPainterPath pressureInkPath(const Stroke &stroke,const QRectF &rect) {
    struct Sample { QPointF point; qreal pressure; };
    QVector<Sample> samples;
    auto map=[&rect](const QPointF &p) { return rect.topLeft()+QPointF(p.x()*rect.width(),p.y()*rect.height()); };
    const auto &points=stroke.points; const auto &pressure=stroke.pressures;
    if (points.isEmpty() || pressure.size()!=points.size()) return {};
    samples.append({map(points.first()),pressure.first()});
    QPointF start=points.first(); qreal startPressure=pressure.first();
    for (int i=1;i+1<points.size();++i) {
        const QPointF end=(points[i]+points[i+1])/2; const qreal endPressure=(pressure[i]+pressure[i+1])/2;
        const QPointF a=map(start), control=map(points[i]), b=map(end);
        const qreal curvature=QLineF((a+b)/2,control).length()/2;
        const int steps=qBound(2,qCeil(std::sqrt(curvature/1.5)),16);
        for (int step=1;step<=steps;++step) {
            const qreal t=qreal(step)/steps;
            const qreal u=1-t;
            samples.append({map(u*u*start+2*u*t*points[i]+t*t*end),u*u*startPressure+2*u*t*pressure[i]+t*t*endPressure});
        }
        start=end; startPressure=endPressure;
    }
    if (points.size()>1) samples.append({map(points.last()),pressure.last()});
    const qreal base=qMax(1.0,rect.width()*stroke.width);
    auto radius=[base](qreal p) { return base*(0.25+0.75*qBound(0.0,p,1.0))/2; };
    QPainterPath shape; shape.setFillRule(Qt::WindingFill);
    if (samples.size()==1) { const qreal r=radius(samples.first().pressure); shape.addEllipse(samples.first().point,r,r); return shape; }
    // Separate clockwise segments preserve ink at crossings and reversals.
    // One filled path avoids dark seams when a stroke has transparency.
    for (int i=0;i<samples.size();++i) {
        const qreal r=radius(samples[i].pressure); shape.addEllipse(samples[i].point,r,r);
        if (i+1==samples.size()) break;
        const QPointF delta=samples[i+1].point-samples[i].point; const qreal length=std::hypot(delta.x(),delta.y());
        if (length<0.0001) continue;
        const QPointF normal(-delta.y()/length,delta.x()/length);
        const QPointF from=normal*r, to=normal*radius(samples[i+1].pressure);
        shape.moveTo(samples[i].point-from); shape.lineTo(samples[i+1].point-to);
        shape.lineTo(samples[i+1].point+to); shape.lineTo(samples[i].point+from); shape.closeSubpath();
    }
    return shape;
}

static void paintInk(QPainter &painter, const QVector<Stroke> &strokes, const QRectF &rect) {
    painter.setRenderHint(QPainter::Antialiasing);
    for (const auto &stroke:strokes) {
        if (stroke.points.isEmpty()) continue;
        if (!stroke.pressures.isEmpty() && stroke.pressures.size()==stroke.points.size()) {
            painter.setPen(Qt::NoPen); painter.setBrush(stroke.color); painter.drawPath(pressureInkPath(stroke,rect)); painter.setBrush(Qt::NoBrush); continue;
        }
        painter.setPen(QPen(stroke.color,qMax(1.0,rect.width()*stroke.width),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if (stroke.points.size()==1) painter.drawPoint(rect.topLeft()+QPointF(stroke.points.first().x()*rect.width(),stroke.points.first().y()*rect.height()));
        else painter.drawPath(inkPath(stroke.points,rect));
    }
}

struct ShortcutSpec { QString id, label; QList<QKeySequence> defaults; };
static QList<ShortcutSpec> shortcutSpecs() {
    return {
        {"previous", QObject::tr("前のページ"), {Qt::Key_Left,Qt::Key_Up,Qt::Key_PageUp}},
        {"next", QObject::tr("次のページ"), {Qt::Key_Right,Qt::Key_Down,Qt::Key_PageDown,Qt::Key_Space}},
        {"first", QObject::tr("最初のページ"), {Qt::Key_Home}},
        {"last", QObject::tr("最後のページ"), {Qt::Key_End}},
        {"zoom_in", QObject::tr("拡大"), {Qt::Key_Plus,Qt::Key_Equal,QKeySequence(QKeySequence::ZoomIn)}},
        {"zoom_out", QObject::tr("縮小"), {Qt::Key_Minus,QKeySequence(QKeySequence::ZoomOut)}},
        {"open", QObject::tr("ライブラリ"), QKeySequence::keyBindings(QKeySequence::Open)},
        {"undo", QObject::tr("取り消し"), QKeySequence::keyBindings(QKeySequence::Undo)},
        {"redo", QObject::tr("やり直し"), QKeySequence::keyBindings(QKeySequence::Redo)},
#ifdef Q_OS_MACOS
        {"fullscreen", QObject::tr("フルスクリーン"), {QKeySequence(Qt::CTRL | Qt::META | Qt::Key_F),QKeySequence(Qt::Key_F11)}}
#else
        {"fullscreen", QObject::tr("フルスクリーン"), {Qt::Key_F11}}
#endif
    };
}

static QList<QKeySequence> shortcutKeys(const ShortcutSpec &spec, QSettings &settings) {
    const QString key="shortcuts/"+spec.id;
    if (!settings.contains(key)) return spec.defaults;
    const QString stored=settings.value(key).toString();
    if (stored.isEmpty()) return {};
    const QKeySequence parsed=QKeySequence::fromString(stored,QKeySequence::PortableText);
    return parsed.isEmpty() ? spec.defaults : QList<QKeySequence>{parsed};
}

static QString shortcutConflict(const QList<ShortcutSpec> &specs, const QMap<QString,QList<QKeySequence>> &keys) {
    struct Seen { QKeySequence key; QString name; };
    QList<Seen> seen;
    seen.append({QKeySequence(Qt::Key_Escape),QObject::tr("フルスクリーンの解除")});
    for (const auto &key:QKeySequence::keyBindings(QKeySequence::Quit)) seen.append({key,QObject::tr("終了")});
    for (const auto &spec:specs) for (const auto &key:keys.value(spec.id)) {
        if (key.isEmpty()) continue;
        for (const auto &entry:seen) {
            const auto a=key[0], b=entry.key[0];
            const bool shiftedAlias=key.count()==1 && entry.key.count()==1 && a.key()==b.key() &&
                ((a.keyboardModifiers()==Qt::ShiftModifier && b.keyboardModifiers()==Qt::NoModifier) ||
                 (b.keyboardModifiers()==Qt::ShiftModifier && a.keyboardModifiers()==Qt::NoModifier));
            if (entry.name!=spec.label && (shiftedAlias || key.matches(entry.key)!=QKeySequence::NoMatch || entry.key.matches(key)!=QKeySequence::NoMatch))
                return QObject::tr("%1 と %2 に同じキーが設定されています: %3").arg(spec.label,entry.name,key.toString(QKeySequence::NativeText));
        }
        seen.append({key,spec.label});
    }
    return {};
}

class ScoreView : public QAbstractScrollArea {
public:
    enum class DisplayMode { Single, TwoPages, Continuous };
    enum class Tool { View, Pen, Highlighter, Eraser };
private:
    QPdfDocument pdf;
    QImage original;
    QMap<int, QImage> rendered;
    QVector<QRectF> pageRects;
    QVector<QSizeF> pageSizes;
    QMap<int, QVector<Stroke>> pages;
    QMap<int, QVector<QVector<Stroke>>> undoHistory, redoHistory;
    QString storage, storageRoot, sourcePath;
    int page = 0, count = 0;
    bool drawing = false, penEnabled = false, dirty = false, pressureEnabled = true;
    int drawingPage = -1, activePage = 0;
    DisplayMode mode = DisplayMode::Single;
    double zoom = 1.0;
    bool rebuilding = false;
    enum class TouchMode { Idle, Pending, Ink, Scroll, Pinch, Suppressed };
    TouchMode touchMode=TouchMode::Idle;
    QPointF touchStart, touchLast;
    QElapsedTimer touchTimer;
    qreal pinchDistance=0, pinchZoom=1;
    bool dirtyBeforeTouch=false, tabletActive=false;
    QColor color = Qt::red;
    QMap<QString,QList<QKeySequence>> navigationKeys;
    Tool tool=Tool::View;
    double penWidth=0.003;
    QVector<QVector<Stroke>> redoBeforeGesture;
    bool gestureChanged=false;
    void checkpoint(int index) {
        auto &history=undoHistory[index]; history.append(pages[index]);
        if (history.size()>30) history.removeFirst();
        redoHistory[index].clear();
    }
    void eraseAt(const QPointF &pos) {
        if (!drawing || drawingPage<0) return;
        auto &strokes=pages[drawingPage]; const QRectF rect=pageViewportRect(drawingPage);
        for (int i=strokes.size()-1;i>=0;--i) {
            const auto &stroke=strokes[i];
            QPainterPathStroker stroker; stroker.setWidth(qMax(18.0,rect.width()*stroke.width+12));
            const QPointF dot=rect.topLeft()+QPointF(stroke.points.first().x()*rect.width(),stroke.points.first().y()*rect.height());
            if ((stroke.points.size()==1 && QLineF(dot,pos).length()<stroker.width()/2) ||
                (stroke.points.size()>1 && stroker.createStroke(inkPath(stroke.points,rect)).contains(pos))) {
                if (!gestureChanged) checkpoint(drawingPage);
                gestureChanged=true; strokes.removeAt(i); dirty=true; viewport()->update();
                break;
            }
        }
    }
    QPointF contentPoint(const QPointF &p) const { return p + QPointF(horizontalScrollBar()->value(), verticalScrollBar()->value()); }
    QPointF normalized(const QPointF &p, int pageIndex) const {
        const QRectF r = pageRects.value(pageIndex);
        if (r.isEmpty()) return {};
        const QPointF c = contentPoint(p);
        return QPointF(qBound(0.0, (c.x()-r.left())/r.width(), 1.0), qBound(0.0, (c.y()-r.top())/r.height(), 1.0));
    }
    bool save() {
        if (!dirty) return true;
        if (storage.isEmpty()) return false;
        QJsonObject root;
        for (auto it = pages.cbegin(); it != pages.cend(); ++it) {
            QJsonArray strokes;
            for (const auto &s : it.value()) {
                QJsonArray points;
                for (const auto &p : s.points) points.append(QJsonArray{p.x(), p.y()});
                QJsonObject saved{{"color", s.color.name(QColor::HexArgb)}, {"width",s.width}, {"points", points}};
                if (!s.pressures.isEmpty() && s.pressures.size()==s.points.size()) { QJsonArray pressures; for (qreal pressure:s.pressures) pressures.append(pressure); saved.insert("pressures",pressures); }
                strokes.append(saved);
            }
            root.insert(QString::number(it.key()), strokes);
        }
        QSaveFile file(storage);
        const QByteArray data = QJsonDocument(root).toJson();
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            QMessageBox::warning(this, tr("保存エラー"), tr("書き込みを保存できませんでした: ") + storage);
            return false;
        }
        dirty = false;
        return true;
    }
    void renderPage() {
        if (rebuilding) return;
        rebuilding = true;
        rendered.clear();
        pageRects = QVector<QRectF>(count);
        const QSizeF available(qMax(1, viewport()->width()-32), qMax(1, viewport()->height()-32));
        qreal contentWidth = viewport()->width(), contentHeight = viewport()->height();
        if (mode == DisplayMode::Continuous) {
            qreal y = 16;
            for (int i=0; i<count; ++i) {
                const QSizeF source = pageSizes.value(i);
                if (source.isEmpty()) continue;
                const qreal width = available.width()*zoom;
                const QSizeF target(width, width*source.height()/source.width());
                contentWidth = qMax(contentWidth, target.width()+32);
                pageRects[i] = QRectF(QPointF(16, y), target);
                y += target.height()+16;
            }
            contentHeight = qMax(contentHeight, y);
            for (QRectF &rect : pageRects) if (!rect.isEmpty()) rect.moveLeft((contentWidth-rect.width())/2);
        } else if (count) {
            const int visibleCount = mode == DisplayMode::TwoPages ? qMin(2,count-page) : 1;
            const qreal cellWidth = (available.width() - (visibleCount-1)*16)/visibleCount;
            QVector<QSizeF> targets;
            qreal totalWidth = 0, maxHeight = 0;
            for (int n=0; n<visibleCount; ++n) {
                QSizeF target = pageSizes.value(page+n).scaled(QSizeF(cellWidth,available.height()),Qt::KeepAspectRatio)*zoom;
                targets.append(target); totalWidth+=target.width(); maxHeight=qMax(maxHeight,target.height());
            }
            totalWidth += (visibleCount-1)*16;
            contentWidth=qMax(contentWidth,totalWidth+32); contentHeight=qMax(contentHeight,maxHeight+32);
            qreal x=(contentWidth-totalWidth)/2;
            for (int n=0; n<visibleCount; ++n) {
                pageRects[page+n]=QRectF(QPointF(x,(contentHeight-targets[n].height())/2),targets[n]);
                x+=targets[n].width()+16;
            }
        }
        horizontalScrollBar()->setPageStep(viewport()->width());
        verticalScrollBar()->setPageStep(viewport()->height());
        horizontalScrollBar()->setRange(0,qMax(0,qCeil(contentWidth)-viewport()->width()));
        verticalScrollBar()->setRange(0,qMax(0,qCeil(contentHeight)-viewport()->height()));
        rebuilding = false;
        viewport()->update();
    }
    int pageAt(const QPointF &point) const {
        const QPointF pos=contentPoint(point);
        for (int i=0;i<pageRects.size();++i) if (pageRects[i].contains(pos)) return i;
        return -1;
    }
    void beginStroke(const QPointF &pos, qreal pressure=-1) {
        int hit=pageAt(pos);
        if (!count || !penEnabled || hit<0) return;
        drawing=true; drawingPage=hit; activePage=hit; gestureChanged=false; redoBeforeGesture=redoHistory[hit];
        if (tool==Tool::Eraser) { eraseAt(pos); return; }
        checkpoint(hit); gestureChanged=true; dirty=true;
        QColor ink=color; if (tool==Tool::Highlighter) ink.setAlpha(90);
        pages[hit].append(Stroke{ink,{normalized(pos,hit)},tool==Tool::Highlighter?qMin(0.04,penWidth*5):penWidth}); viewport()->update();
        if (tool==Tool::Pen && std::isfinite(pressure) && pressure>=0) pages[hit].last().pressures.append(qBound(0.0,pressure,1.0));
    }
    void moveStroke(const QPointF &pos, qreal pressure=-1) {
        if (!drawing || drawingPage<0) return;
        if (tool==Tool::Eraser) { eraseAt(pos); return; }
        auto &points=pages[drawingPage].last().points;
        const QPointF next=normalized(pos,drawingPage);
        if (QLineF(points.last(),next).length()<0.00001) return;
        const QRectF r=pageViewportRect(drawingPage);
        auto map=[&r](const QPointF &p) { return r.topLeft()+QPointF(p.x()*r.width(),p.y()*r.height()); };
        QRectF changed(map(next),QSizeF(1,1));
        for (int i=qMax(0,static_cast<int>(points.size())-3);i<points.size();++i) changed=changed.united(QRectF(map(points[i]),QSizeF(1,1)));
        points.append(next);
        auto &pressures=pages[drawingPage].last().pressures;
        if (!pressures.isEmpty()) pressures.append(std::isfinite(pressure) && pressure>=0?qBound(0.0,pressure,1.0):pressures.last());
        const int margin=qCeil(qMax(1.0,r.width()*pages[drawingPage].last().width))+4;
        viewport()->update(changed.toAlignedRect().adjusted(-margin,-margin,margin,margin));
    }
    void endStroke() { if (drawing) { drawing=false; drawingPage=-1; save(); } }
    void cancelTouchStroke() {
        if (touchMode==TouchMode::Ink && drawing && drawingPage>=0) {
            if (gestureChanged && !undoHistory[drawingPage].isEmpty()) pages[drawingPage]=undoHistory[drawingPage].takeLast();
            if (gestureChanged) redoHistory[drawingPage]=redoBeforeGesture;
            dirty=dirtyBeforeTouch;
            drawing=false; drawingPage=-1; viewport()->update();
        }
    }
    bool handleTouch(QTouchEvent *event) {
        if (!count) { event->ignore(); return false; }
        if (tabletActive) { event->accept(); return true; }
        const auto points=event->points();
        QList<QPointF> active;
        for (const auto &point:points) if (point.state()!=QEventPoint::State::Released) active.append(point.position());
        if (event->type()==QEvent::TouchCancel) {
            cancelTouchStroke(); touchMode=TouchMode::Idle; event->accept(); return true;
        }
        if (event->type()==QEvent::TouchBegin && !active.isEmpty()) {
            touchStart=touchLast=active.first(); touchTimer.start();
            dirtyBeforeTouch=dirty;
            if (penEnabled) { touchMode=TouchMode::Ink; beginStroke(touchStart); }
            else touchMode=TouchMode::Pending;
        }
        if (active.size()>=2) {
            const qreal distance=QLineF(active[0],active[1]).length();
            if (touchMode!=TouchMode::Pinch) {
                cancelTouchStroke(); touchMode=TouchMode::Pinch;
                pinchDistance=qMax(1.0,distance); pinchZoom=zoom;
            } else if (distance>0) setZoom(pinchZoom*distance/pinchDistance);
        } else if (event->type()==QEvent::TouchUpdate && !active.isEmpty()) {
            const QPointF pos=active.first();
            if (touchMode==TouchMode::Pinch) touchMode=TouchMode::Suppressed;
            else if (touchMode==TouchMode::Ink) moveStroke(pos);
            else if (touchMode==TouchMode::Pending && mode==DisplayMode::Continuous && qAbs(pos.y()-touchStart.y())>12 && qAbs(pos.y()-touchStart.y())>qAbs(pos.x()-touchStart.x())) touchMode=TouchMode::Scroll;
            if (touchMode==TouchMode::Scroll) verticalScrollBar()->setValue(verticalScrollBar()->value()-qRound(pos.y()-touchLast.y()));
            touchLast=pos;
        }
        if (event->type()==QEvent::TouchEnd) {
            const QPointF end=points.isEmpty()?touchLast:points.first().position();
            if (touchMode==TouchMode::Ink) { moveStroke(end); endStroke(); }
            else if (touchMode==TouchMode::Pending) {
                const QPointF delta=end-touchStart;
                if (qAbs(delta.x())>=50 && qAbs(delta.x())>qAbs(delta.y())) changePage(delta.x()<0?1:-1);
                else if (qAbs(delta.x())<12 && qAbs(delta.y())<12 && touchTimer.elapsed()<500) {
                    if (touchStart.y()<80 && onTopTap) onTopTap();
                    else if (mode!=DisplayMode::Continuous) {
                        const qreal edge=qMin(100.0,viewport()->width()*0.2);
                        if (touchStart.x()<edge) changePage(-1);
                        else if (touchStart.x()>viewport()->width()-edge) changePage(1);
                    }
                }
            }
            touchMode=TouchMode::Idle;
        }
        event->accept(); return true;
    }
protected:
    void wheelEvent(QWheelEvent *event) override {
        if (count && !drawing && (event->modifiers() & Qt::ControlModifier) && event->angleDelta().y()!=0) {
            setZoom(zoom*(event->angleDelta().y()>0?1.2:1.0/1.2)); event->accept(); return;
        }
        QAbstractScrollArea::wheelEvent(event);
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (count) {
            const QKeySequence pressed(event->keyCombination());
            const QKeySequence withoutShift(QKeyCombination(event->modifiers() & ~Qt::ShiftModifier,Qt::Key(event->key())));
            auto matches=[&](const QString &id) { const auto keys=navigationKeys.value(id); return keys.contains(pressed) || ((event->modifiers()==Qt::ShiftModifier) && keys.contains(withoutShift)); };
            if (matches("previous")) changePage(-1);
            else if (matches("next")) changePage(1);
            else if (matches("first")) goToPage(0);
            else if (matches("last")) goToPage(count-1);
            else if (matches("zoom_in")) setZoom(zoom*1.2);
            else if (matches("zoom_out")) setZoom(zoom/1.2);
            else { QAbstractScrollArea::keyPressEvent(event); return; }
            event->accept(); return;
        }
        QAbstractScrollArea::keyPressEvent(event);
    }
    bool viewportEvent(QEvent *event) override {
        if (event->type()==QEvent::TouchBegin || event->type()==QEvent::TouchUpdate || event->type()==QEvent::TouchEnd || event->type()==QEvent::TouchCancel)
            return handleTouch(static_cast<QTouchEvent*>(event));
        if (event->type()==QEvent::NativeGesture) {
            auto *gesture=static_cast<QNativeGestureEvent*>(event);
            if (count && !drawing && gesture->gestureType()==Qt::ZoomNativeGesture) {
                setZoom(zoom*qMax(0.1,1.0+gesture->value())); event->accept(); return true;
            }
        }
        if (event->type()==QEvent::TabletPress || event->type()==QEvent::TabletMove || event->type()==QEvent::TabletRelease) {
            if (event->type()==QEvent::TabletPress) { cancelTouchStroke(); touchMode=TouchMode::Suppressed; tabletActive=true; }
            tabletEvent(static_cast<QTabletEvent*>(event));
            if (event->type()==QEvent::TabletRelease) tabletActive=false;
            return event->isAccepted();
        }
        return QAbstractScrollArea::viewportEvent(event);
    }
    void resizeEvent(QResizeEvent *e) override { QAbstractScrollArea::resizeEvent(e); renderPage(); }
    void paintEvent(QPaintEvent *event) override {
        QPainter p(viewport()); p.fillRect(event->rect(), QColor("#202020"));
        if (!count) {
            const QPointF center=viewport()->rect().center();
            const QPixmap icon(":/icons/android-chrome-512x512.png");
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            if (!icon.isNull()) p.drawPixmap(QRectF(center.x()-48,center.y()-105,96,96),icon,QRectF(icon.rect()));
            p.setPen(QColor("#f2f2f2"));
            QFont title=p.font(); title.setPointSizeF(title.pointSizeF()+5); title.setBold(true); p.setFont(title);
            p.drawText(QRectF(0,center.y()+3,viewport()->width(),32),Qt::AlignCenter,tr("SuperSheets Music"));
            QFont detail=title; detail.setPointSizeF(qMax(9.0,title.pointSizeF()-5)); detail.setBold(false); p.setFont(detail); p.setPen(QColor("#b8b8b8"));
            p.drawText(QRectF(0,center.y()+40,viewport()->width(),28),Qt::AlignCenter,tr("「ライブラリ」から楽譜をインポートしてください"));
            return;
        }
        p.translate(-horizontalScrollBar()->value(), -verticalScrollBar()->value());
        const QRectF exposed = event->rect().translated(horizontalScrollBar()->value(),verticalScrollBar()->value());
        p.setRenderHint(QPainter::Antialiasing);
        for (int i=0;i<pageRects.size();++i) {
            const QRectF rect=pageRects[i];
            if (rect.isEmpty() || !rect.intersects(exposed)) continue;
            if (!rendered.contains(i)) {
                const qreal dpr=devicePixelRatioF();
                QSize size(qMax(1,qRound(rect.width()*dpr)),qMax(1,qRound(rect.height()*dpr)));
                if (size.width()>4096 || size.height()>4096) size.scale(4096,4096,Qt::KeepAspectRatio);
                QImage image = pdf.status()==QPdfDocument::Status::Ready ? pdf.render(i,size) : original.scaled(size,Qt::KeepAspectRatio,Qt::SmoothTransformation);
                qint64 used=0;
                for (const auto &cached : rendered) used+=cached.sizeInBytes();
                while (!rendered.isEmpty() && used+image.sizeInBytes()>64*1024*1024) {
                    used-=rendered.begin().value().sizeInBytes(); rendered.erase(rendered.begin());
                }
                rendered.insert(i,image);
            }
            p.drawImage(rect,rendered.value(i));
            paintInk(p,pages.value(i),rect);
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button()==Qt::LeftButton) beginStroke(e->position());
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        moveStroke(e->position());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button()==Qt::LeftButton) { moveStroke(e->position()); endStroke(); }
    }
    void tabletEvent(QTabletEvent *e) override {
        if (!count || !penEnabled) { e->ignore(); return; }
        const qreal pressure=pressureEnabled?e->pressure():-1;
        if (e->type()==QEvent::TabletPress) beginStroke(e->position(),pressure);
        else if (e->type()==QEvent::TabletMove && drawing) moveStroke(e->position(),pressure);
        else if (e->type()==QEvent::TabletRelease && drawing) { moveStroke(e->position(),pressure); endStroke(); }
        else { e->ignore(); return; }
        e->accept();
    }
public:
    std::function<void()> onPageChanged;
    std::function<void()> onTopTap;
    explicit ScoreView(QWidget *parent=nullptr, const QString &root={}) : QAbstractScrollArea(parent), storageRoot(root) {
        for (const auto &spec:shortcutSpecs()) navigationKeys.insert(spec.id,spec.defaults);
        setMinimumSize(200,200);
        setFocusPolicy(Qt::StrongFocus);
        viewport()->setAttribute(Qt::WA_AcceptTouchEvents);
        viewport()->setMouseTracking(true);
        connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
            if (rebuilding || mode!=DisplayMode::Continuous || pageRects.isEmpty()) return;
            const qreal target=verticalScrollBar()->value()+viewport()->height()/3.0;
            int found=0;
            for (int i=0;i<pageRects.size();++i) if (pageRects[i].top()<=target) found=i; else break;
            if (found!=page) { page=found; activePage=page; if (onPageChanged) onPageChanged(); }
            viewport()->update();
        });
    }
    bool open(const QString &path) {
        if (!save()) return false;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&f)) return false;
        const QString id = QString::fromLatin1(hash.result().toHex());
        if (drawing) { drawing = false; save(); }
        pdf.close(); original = {}; rendered.clear(); pageRects.clear(); pageSizes.clear(); count = 0; page = 0; activePage=0; pages.clear(); undoHistory.clear(); redoHistory.clear(); storage.clear(); sourcePath.clear(); viewport()->update();
        if (QFileInfo(path).suffix().compare("pdf", Qt::CaseInsensitive)==0) {
            if (pdf.load(path) != QPdfDocument::Error::None || pdf.pageCount()==0) return false;
            count = pdf.pageCount();
        } else {
            QImageReader reader(path); reader.setAutoTransform(true); original = reader.read();
            if (original.isNull()) return false;
            count=1;
        }
        for (int i=0;i<count;++i) {
            QSizeF sz = pdf.status()==QPdfDocument::Status::Ready ? pdf.pagePointSize(i) : QSizeF(original.size());
            pageSizes.append(sz.isEmpty() ? QSizeF(1,1) : sz);
        }
        const QString dir = (storageRoot.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : storageRoot) + "/annotations";
        if (!QDir().mkpath(dir)) { QMessageBox::warning(this, tr("保存エラー"), tr("保存先を作成できません")); count=0; return false; }
        storage=dir+"/"+id+".json";
        QFile saved(storage);
        if (saved.exists()) {
            if (!saved.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, tr("読み込みエラー"), tr("注釈を読み込めません")); storage.clear(); count=0; return false; }
            QJsonParseError error; const auto doc=QJsonDocument::fromJson(saved.readAll(), &error);
            if (error.error != QJsonParseError::NoError || !doc.isObject()) { QMessageBox::warning(this, tr("読み込みエラー"), tr("注釈ファイルが不正です")); storage.clear(); count=0; return false; }
            const auto root=doc.object();
            for (auto it=root.begin();it!=root.end();++it) {
                bool ok=false; int n=it.key().toInt(&ok); if (!ok || n<0 || n>=count || !it.value().isArray()) continue;
                for (const auto &v:it.value().toArray()) {
                    auto o=v.toObject(); Stroke s{QColor(o.value("color").toString()),{}};
                    s.width=qBound(0.0005,o.value("width").toDouble(0.003),0.04);
                    for (const auto &point:o.value("points").toArray()) { auto a=point.toArray(); if (a.size()==2) s.points.append(QPointF(a[0].toDouble(),a[1].toDouble())); }
                    const auto pressure=o.value("pressures").toArray();
                    if (pressure.size()==s.points.size() && !pressure.isEmpty()) { for (const auto &value:pressure) { if (!value.isDouble()) { s.pressures.clear(); break; } s.pressures.append(qBound(0.0,value.toDouble(),1.0)); } }
                    if (!s.points.isEmpty()) pages[n].append(s);
                }
            }
        }
        sourcePath=QFileInfo(path).canonicalFilePath();
        renderPage(); if (mode==DisplayMode::Continuous && !pageRects.isEmpty()) verticalScrollBar()->setValue(qRound(pageRects[0].top()));
        if (onPageChanged) onPageChanged();
        return true;
    }
    void goToPage(int index) {
        if (!count) return;
        drawing=false; drawingPage=-1; if (!save()) return;
        page=qBound(0,index,count-1); activePage=page;
        if (mode==DisplayMode::Continuous) verticalScrollBar()->setValue(qRound(pageRects.value(page).top()));
        else renderPage();
        if (onPageChanged) onPageChanged();
    }
    void changePage(int delta) { goToPage(page+delta*(mode==DisplayMode::TwoPages ? 2 : 1)); }
    int currentPage() const { return count ? page+1 : 0; }
    int pageCount() const { return count; }
    QString filePath() const { return sourcePath; }
    QRectF pageViewportRect(int index) const { return pageRects.value(index).translated(-horizontalScrollBar()->value(),-verticalScrollBar()->value()); }
    DisplayMode displayMode() const { return mode; }
    void setDisplayMode(DisplayMode value) {
        if (mode==value || !save()) return;
        drawing=false; drawingPage=-1; mode=value;
        verticalScrollBar()->setValue(0); horizontalScrollBar()->setValue(0);
        renderPage();
        if (mode==DisplayMode::Continuous && count) verticalScrollBar()->setValue(qRound(pageRects.value(page).top()));
        if (onPageChanged) onPageChanged();
    }
    void setZoom(double value) { if (!save()) return; zoom=qBound(0.5,value,3.0); renderPage(); if (mode==DisplayMode::Continuous && count) verticalScrollBar()->setValue(qRound(pageRects.value(page).top())); }
    double zoomFactor() const { return zoom; }
    void setNavigationKeys(const QMap<QString,QList<QKeySequence>> &keys) { navigationKeys=keys; }
    void setTool(Tool value) { if (drawing) endStroke(); tool=value; penEnabled=value!=Tool::View; viewport()->setCursor(penEnabled ? Qt::CrossCursor : Qt::ArrowCursor); }
    void setPen(bool on) { setTool(on?Tool::Pen:Tool::View); }
    void setPenWidth(double value) { penWidth=qBound(0.001,value,0.02); }
    void setPressureEnabled(bool enabled) { pressureEnabled=enabled; }
    void chooseColor() { QColor c=QColorDialog::getColor(color,this); if (c.isValid()) color=c; }
    void undo() { if (drawing) endStroke(); if (!undoHistory[activePage].isEmpty()) { redoHistory[activePage].append(pages[activePage]); pages[activePage]=undoHistory[activePage].takeLast(); dirty=true; save(); viewport()->update(); } }
    void redo() { if (drawing) endStroke(); if (!redoHistory[activePage].isEmpty()) { undoHistory[activePage].append(pages[activePage]); pages[activePage]=redoHistory[activePage].takeLast(); dirty=true; save(); viewport()->update(); } }
    bool exportPdf(const QString &path, QString *error) {
        if (!count) { *error=tr("楽譜を開いてください。"); return false; }
        if (!flush()) { *error=tr("書き込みを保存できませんでした。"); return false; }
        const QString destination=QFileInfo(path).canonicalFilePath();
        if (!destination.isEmpty() && (destination==sourcePath || destination==QFileInfo(storage).canonicalFilePath())) {
            *error=tr("元の楽譜や注釈とは別のファイル名を指定してください。"); return false;
        }
        QSaveFile output(path);
        if (!output.open(QIODevice::WriteOnly)) { *error=tr("保存先を開けません: ")+output.errorString(); return false; }
        bool ok=true;
        {
            QPdfWriter writer(&output); writer.setResolution(144);
            writer.setPageMargins(QMarginsF(0,0,0,0),QPageLayout::Point);
            auto setSize=[&](int index) { return writer.setPageSize(QPageSize(pageSizes[index],QPageSize::Point,QString(),QPageSize::ExactMatch)); };
            if (!setSize(0)) { *error=tr("ページの大きさを設定できません。"); return false; }
            QPainter painter;
            if (!painter.begin(&writer)) { *error=tr("PDFを作成できません。"); return false; }
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            for (int i=0;i<count;++i) {
                if (i>0 && (!setSize(i) || !writer.newPage())) { *error=tr("PDFのページを作成できません。"); ok=false; break; }
                const QRectF target(0,0,writer.width(),writer.height());
                QSizeF scaled=pageSizes[i]*2.0;
                if (scaled.width()>5000 || scaled.height()>5000) scaled.scale(5000,5000,Qt::KeepAspectRatio);
                const QSize renderSize(qMax(1,qCeil(scaled.width())),qMax(1,qCeil(scaled.height())));
                const QImage image=pdf.status()==QPdfDocument::Status::Ready ? pdf.render(i,renderSize) : original;
                if (image.isNull()) { *error=tr("ページ %1 を読み込めません。").arg(i+1); ok=false; break; }
                painter.fillRect(target,Qt::white); painter.drawImage(target,image); paintInk(painter,pages.value(i),target);
            }
            if (!painter.end()) { *error=tr("PDFを書き込めません。"); ok=false; }
        }
        if (!ok) { output.cancelWriting(); return false; }
        if (!output.commit()) { *error=tr("PDFを保存できません: ")+output.errorString(); return false; }
        return true;
    }
    bool flush() { drawing=false; drawingPage=-1; return save(); }
};

class MainWindow : public QMainWindow {
public:
    ScoreView *view = nullptr;
    QAction *fullscreenAction = nullptr;
    std::function<void(bool)> onFullscreenChanged;
protected:
    void changeEvent(QEvent *event) override {
        QMainWindow::changeEvent(event);
        if (event->type()==QEvent::WindowStateChange && fullscreenAction) {
            const QSignalBlocker blocker(fullscreenAction);
            fullscreenAction->setChecked(isFullScreen());
            if (onFullscreenChanged) onFullscreenChanged(isFullScreen());
        }
    }
    void closeEvent(QCloseEvent *event) override {
        if (view && !view->flush()) { event->ignore(); return; }
        QMainWindow::closeEvent(event);
    }
};

class AutoScrollController : public QObject {
    ScoreView *view;
    QTimer timer;
    QElapsedTimer elapsed;
    qreal fraction=0;
    int speed=40;
public:
    std::function<void()> onStopped;
    explicit AutoScrollController(ScoreView *score, QObject *parent=nullptr) : QObject(parent),view(score) {
        timer.setInterval(33);
        connect(&timer,&QTimer::timeout,this,[this] { advance(elapsed.restart()); });
    }
    void setSpeed(int value) { speed=qBound(5,value,500); }
    bool isActive() const { return timer.isActive(); }
    void stop() { if (!timer.isActive()) return; timer.stop(); fraction=0; if (onStopped) onStopped(); }
    void start() {
        if (!view->pageCount() || view->displayMode()!=ScoreView::DisplayMode::Continuous || view->verticalScrollBar()->value()>=view->verticalScrollBar()->maximum()) { if (onStopped) onStopped(); return; }
        fraction=0; elapsed.start(); timer.start();
    }
    void advance(qint64 milliseconds) {
        if (!isActive()) return;
        if (view->displayMode()!=ScoreView::DisplayMode::Continuous || !view->pageCount()) { stop(); return; }
        fraction+=speed*qMax<qint64>(0,milliseconds)/1000.0;
        const int pixels=qFloor(fraction); fraction-=pixels;
        if (pixels) view->verticalScrollBar()->setValue(view->verticalScrollBar()->value()+pixels);
        if (view->verticalScrollBar()->value()>=view->verticalScrollBar()->maximum()) stop();
    }
};

static QString importScore(const QString &source, const QString &root, QString *error, const QString &displayName={}) {
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) { *error=QObject::tr("ファイルを読み込めません"); return {}; }
    const QString suffix=QFileInfo(source).suffix().toLower();
    if (suffix=="pdf") {
        QPdfDocument document; if (document.load(source)!=QPdfDocument::Error::None || document.pageCount()==0) { *error=QObject::tr("PDFを読み込めません"); return {}; }
    } else {
        QImageReader reader(source); if (!reader.canRead()) { *error=QObject::tr("画像を読み込めません"); return {}; }
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&input) || !input.seek(0)) { *error=QObject::tr("ファイルを読み込めません"); return {}; }
    const QString directory=root+"/library";
    if (!QDir().mkpath(directory)) { *error=QObject::tr("ライブラリを作成できません"); return {}; }
    QString name=displayName.isEmpty()?QFileInfo(source).fileName():QFileInfo(displayName).fileName();
    if (!displayName.isEmpty() && QFileInfo(name).suffix().compare(suffix,Qt::CaseInsensitive)!=0) name+="."+suffix;
    const QString target=directory+"/"+QString::fromLatin1(hash.result().toHex())+"-"+name;
    if (QFile::exists(target)) return target;
    QSaveFile output(target);
    if (!output.open(QIODevice::WriteOnly)) { *error=QObject::tr("ライブラリに保存できません"); return {}; }
    while (!input.atEnd()) {
        const QByteArray data=input.read(1024*1024);
        if (data.isEmpty() || output.write(data)!=data.size()) { *error=QObject::tr("ファイルをコピーできません"); return {}; }
    }
    if (!output.commit()) { *error=QObject::tr("ライブラリに保存できません"); return {}; }
    return target;
}

static bool isNewerRelease(const QByteArray &body, const QString &current) {
    QJsonParseError error;
    auto document = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray()) return false;
    for (const QJsonValue &entry : document.array()) {
        auto release = entry.toObject();
        if (release.value("draft").toBool()) continue;
        QString tag = release.value("tag_name").toString();
        if (tag.startsWith('v')) tag.remove(0, 1);
        qsizetype parsed = 0;
        QVersionNumber remote = QVersionNumber::fromString(tag, &parsed);
        if (!remote.isNull() && parsed == tag.size() && remote.segmentCount() == 3
            && QVersionNumber::compare(remote, QVersionNumber::fromString(current)) > 0) return true;
    }
    return false;
}

static QMap<QString,QList<QKeySequence>> loadShortcuts(QSettings &settings) {
    QMap<QString,QList<QKeySequence>> result;
    const auto specs=shortcutSpecs();
    for (const auto &spec:specs) result.insert(spec.id,shortcutKeys(spec,settings));
    if (!shortcutConflict(specs,result).isEmpty()) {
        for (const auto &spec:specs) result[spec.id]=spec.defaults;
    }
    return result;
}

static void showSettings(QWidget *parent, QSettings &settings, QAction *updates, const std::function<void()> &apply) {
    QDialog dialog(parent); dialog.setWindowTitle(QObject::tr("設定")); dialog.resize(580,620);
    auto *layout=new QVBoxLayout(&dialog); auto *tabs=new QTabWidget(&dialog); layout->addWidget(tabs);
    auto *scroll=new QScrollArea(tabs); scroll->setWidgetResizable(true); scroll->setFrameShape(QFrame::NoFrame);
    auto *shortcutPage=new QWidget(scroll); auto *form=new QFormLayout(shortcutPage); form->setVerticalSpacing(10);
    auto *description=new QLabel(QObject::tr("楽譜上で使うキーやアプリの操作を変更できます。×で無効化できます。初期値に戻すと標準の複数キーも復元します。"),shortcutPage);
    description->setWordWrap(true); form->addRow(description);
    const auto specs=shortcutSpecs(); const auto current=loadShortcuts(settings);
    QMap<QString,QKeySequenceEdit*> editors;
    for (const auto &spec:specs) {
        auto *editor=new QKeySequenceEdit(shortcutPage); editor->setMaximumSequenceLength(1); editor->setClearButtonEnabled(true); editor->setMinimumHeight(40);
        const auto keys=current.value(spec.id); if (!keys.isEmpty()) editor->setKeySequence(keys.first());
        editor->setAccessibleName(spec.label); form->addRow(spec.label,editor); editors.insert(spec.id,editor);
    }
    scroll->setWidget(shortcutPage); tabs->addTab(scroll,QObject::tr("ショートカット"));
    auto *updatePage=new QWidget(tabs); auto *updateLayout=new QVBoxLayout(updatePage);
    auto *version=new QLabel(QObject::tr("現在のバージョン: %1").arg(QStringLiteral(SUPERSHEETS_VERSION)),updatePage); updateLayout->addWidget(version);
    auto *explanation=new QLabel(QObject::tr("GitHubで新しいベータ版を確認します。新しい版があればダウンロードページを開きます。インストールは手動で行います。"),updatePage); explanation->setWordWrap(true); updateLayout->addWidget(explanation);
    auto *check=new QPushButton(QObject::tr("更新を確認"),updatePage); check->setEnabled(updates->isEnabled()); check->setMinimumHeight(42); updateLayout->addWidget(check,0,Qt::AlignLeft); updateLayout->addStretch();
    QObject::connect(check,&QPushButton::clicked,updates,&QAction::trigger);
    QObject::connect(updates,&QAction::changed,&dialog,[check,updates] { check->setEnabled(updates->isEnabled()); });
    tabs->addTab(updatePage,QObject::tr("アップデート"));
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::RestoreDefaults,&dialog); layout->addWidget(buttons);
    for (auto *button:buttons->buttons()) button->setMinimumHeight(40);
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults),&QPushButton::clicked,&dialog,[&] {
        for (const auto &spec:specs) editors[spec.id]->setKeySequence(spec.defaults.isEmpty()?QKeySequence():spec.defaults.first());
    });
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&] {
        QMap<QString,QList<QKeySequence>> chosen;
        for (const auto &spec:specs) {
            const auto value=editors[spec.id]->keySequence();
            if (!spec.defaults.isEmpty() && value==spec.defaults.first()) chosen[spec.id]=spec.defaults;
            else if (!value.isEmpty()) chosen[spec.id]={value};
        }
        const QString conflict=shortcutConflict(specs,chosen);
        if (!conflict.isEmpty()) { QMessageBox::warning(&dialog,QObject::tr("ショートカットの重複"),conflict); return; }
        for (const auto &spec:specs) {
            const auto value=editors[spec.id]->keySequence(); const QString key="shortcuts/"+spec.id;
            if (!spec.defaults.isEmpty() && value==spec.defaults.first()) settings.remove(key);
            else settings.setValue(key,value.toString(QKeySequence::PortableText));
        }
        settings.sync();
        if (settings.status()!=QSettings::NoError) { QMessageBox::warning(&dialog,QObject::tr("保存エラー"),QObject::tr("設定を保存できませんでした。")); return; }
        apply(); dialog.accept();
    });
    dialog.exec();
}

#ifndef SUPERSHEETS_TEST
int main(int argc, char **argv) {
    QApplication app(argc,argv); app.setApplicationName("SuperSheetsNative");
    QFont interfaceFont=app.font();
    if (interfaceFont.pointSizeF()>0 && interfaceFont.pointSizeF()<11.0) { interfaceFont.setPointSizeF(11.0); app.setFont(interfaceFont); }
    app.setWindowIcon(QIcon(":/icons/android-chrome-512x512.png"));
    MainWindow window; window.setWindowTitle("SuperSheets Music Native");
    auto *view=new ScoreView; window.view=view;
    auto *fileMenu=window.menuBar()->addMenu(QObject::tr("ファイル"));
    auto *viewMenu=window.menuBar()->addMenu(QObject::tr("表示"));
    auto *editMenu=window.menuBar()->addMenu(QObject::tr("書き込み"));
    auto *helpMenu=window.menuBar()->addMenu(QObject::tr("ヘルプ"));
#ifdef SUPERSHEETS_ENABLE_PEER_SYNC
    auto *peer=new PeerSync(&window);
    struct SyncUiState { bool remotePageChange=false; QString sharedFile; };
    auto syncState=std::make_shared<SyncUiState>();
#endif
    auto makeAction=[&window](const QString &text, QStyle::StandardPixmap icon) { return new QAction(window.style()->standardIcon(icon),text,&window); };
    auto *open=makeAction(QObject::tr("ライブラリ"),QStyle::SP_DialogOpenButton);
    auto *prev=makeAction(QObject::tr("前"),QStyle::SP_ArrowBack); prev->setToolTip(QObject::tr("前のページ"));
    auto *next=makeAction(QObject::tr("次"),QStyle::SP_ArrowForward); next->setToolTip(QObject::tr("次のページ"));
    auto *pen=new QAction(QObject::tr("ペン"),&window); pen->setCheckable(true);
    auto *reading=new QAction(QObject::tr("閲覧"),&window); reading->setCheckable(true); reading->setChecked(true);
    auto *highlighter=new QAction(QObject::tr("マーカー"),&window); highlighter->setCheckable(true);
    auto *eraser=new QAction(QObject::tr("消しゴム"),&window); eraser->setCheckable(true);
    auto *tools=new QActionGroup(&window); tools->setExclusive(true);
    for (auto *action : {reading,pen,highlighter,eraser}) tools->addAction(action);
    auto *color=new QAction(QObject::tr("ペンの色"),&window);
    auto *undo=new QAction(QObject::tr("書き込みを取り消す"),&window);
    auto *redo=new QAction(QObject::tr("やり直す"),&window);
    auto *updates=new QAction(QObject::tr("更新を確認"),&window);
    auto *pageNumber=new QSpinBox(&window); pageNumber->setRange(0,0); pageNumber->setPrefix(QObject::tr("ページ "));
    pageNumber->setMinimumHeight(42);
    pageNumber->setAccessibleName(QObject::tr("表示ページ"));
    auto *pageTotal=new QLabel(" / 0",&window);
    fileMenu->addAction(open);
    auto *exportAction=fileMenu->addAction(QObject::tr("書き込みをPDFで書き出し…")); exportAction->setEnabled(false);
    auto *quit=fileMenu->addAction(QObject::tr("終了")); quit->setMenuRole(QAction::QuitRole); quit->setShortcut(QKeySequence::Quit);
    QObject::connect(quit,&QAction::triggered,&window,&QWidget::close);
    auto *central=new QWidget(&window); window.setCentralWidget(central);
    auto *mainLayout=new QVBoxLayout(central); mainLayout->setContentsMargins(0,0,0,0); mainLayout->setSpacing(0);
    auto *header=new QWidget(central); auto *headerLayout=new QHBoxLayout(header); headerLayout->setContentsMargins(16,4,16,4);
    auto *navigation=new QTabBar(header); navigation->setExpanding(false); navigation->addTab(QObject::tr("ホーム")); navigation->addTab(QObject::tr("楽譜"));
    navigation->setStyleSheet("QTabBar::tab { min-height: 36px; min-width: 80px; padding: 3px 12px; }");
    headerLayout->addWidget(navigation); headerLayout->addStretch(); mainLayout->addWidget(header);
    auto *stack=new QStackedWidget(central); mainLayout->addWidget(stack,1);
    auto *home=new QWidget(stack); auto *homeOuter=new QVBoxLayout(home); homeOuter->setContentsMargins(24,20,24,20);
    auto *homeContent=new QWidget(home); homeContent->setMaximumWidth(900); auto *homeLayout=new QVBoxLayout(homeContent); homeLayout->setSpacing(14);
    auto *welcome=new QLabel(QObject::tr("あなたの楽譜"),homeContent); QFont heading=welcome->font(); heading.setPointSizeF(heading.pointSizeF()+8); heading.setBold(true); welcome->setFont(heading); homeLayout->addWidget(welcome);
    auto *hint=new QLabel(QObject::tr("PDFや画像を取り込んで、楽譜を開きましょう。"),homeContent); hint->setWordWrap(true); homeLayout->addWidget(hint);
    auto *homeButtons=new QHBoxLayout; auto *importButton=new QPushButton(QObject::tr("楽譜をインポート…"),homeContent); importButton->setMinimumHeight(48); importButton->setIcon(window.style()->standardIcon(QStyle::SP_DialogOpenButton)); homeButtons->addWidget(importButton);
    auto *openButton=new QPushButton(QObject::tr("選択した楽譜を開く"),homeContent); openButton->setMinimumHeight(48); homeButtons->addWidget(openButton); homeButtons->addStretch(); homeLayout->addLayout(homeButtons);
    auto *libraryLabel=new QLabel(QObject::tr("ライブラリ"),homeContent); QFont subheading=libraryLabel->font(); subheading.setPointSizeF(subheading.pointSizeF()+2); subheading.setBold(true); libraryLabel->setFont(subheading); homeLayout->addWidget(libraryLabel);
    auto *listControls=new QHBoxLayout; auto *listChoice=new QComboBox(homeContent); listChoice->setMinimumHeight(44); listChoice->setAccessibleName(QObject::tr("表示するセットリスト")); listChoice->addItem(QObject::tr("すべての楽譜")); listControls->addWidget(listChoice,1);
    auto *newList=new QPushButton(QObject::tr("リスト作成"),homeContent); newList->setMinimumHeight(44); listControls->addWidget(newList);
    auto *addToList=new QPushButton(QObject::tr("リストに追加"),homeContent); addToList->setMinimumHeight(44); listControls->addWidget(addToList);
    auto *manageList=new QPushButton(QObject::tr("リスト管理"),homeContent); manageList->setMinimumHeight(44);
    auto *manageMenu=new QMenu(manageList); auto *renameList=manageMenu->addAction(QObject::tr("名前を変更…")); auto *deleteList=manageMenu->addAction(QObject::tr("リストを削除…")); manageList->setMenu(manageMenu); listControls->addWidget(manageList); homeLayout->addLayout(listControls);
    auto *library=new QListWidget(homeContent); library->setAccessibleName(QObject::tr("楽譜ライブラリ")); library->setStyleSheet("QListWidget::item { padding: 12px; }"); homeLayout->addWidget(library,1);
    auto *orderControls=new QHBoxLayout;
    auto *moveUp=new QPushButton(QObject::tr("上へ"),homeContent); auto *moveDown=new QPushButton(QObject::tr("下へ"),homeContent); auto *removeFromList=new QPushButton(QObject::tr("リストから外す"),homeContent);
    for (auto *button:{moveUp,moveDown,removeFromList}) { button->setMinimumHeight(44); orderControls->addWidget(button); }
    orderControls->addStretch(); homeLayout->addLayout(orderControls);
    auto *emptyHint=new QLabel(QObject::tr("楽譜をインポートするとここに表示されます。"),homeContent); emptyHint->setWordWrap(true); homeLayout->addWidget(emptyHint);
    homeOuter->addWidget(homeContent,1); stack->addWidget(home);
    auto *reader=new QWidget(stack); auto *readerLayout=new QVBoxLayout(reader); readerLayout->setContentsMargins(0,0,0,0); readerLayout->setSpacing(0);
    auto makeToolbar=[&](QWidget *parent) { auto *bar=new QToolBar(parent); bar->setMovable(false); bar->setIconSize(QSize(22,22)); bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon); bar->setStyleSheet("QToolBar { spacing: 6px; padding: 4px 8px; border: 0; }"); return bar; };
    auto *pageToolbar=makeToolbar(reader); pageToolbar->addAction(prev); pageToolbar->addWidget(pageNumber); pageToolbar->addWidget(pageTotal); pageToolbar->addAction(next); readerLayout->addWidget(pageToolbar);
    auto *toolTabs=new QTabWidget(reader); auto *displayToolbar=makeToolbar(toolTabs); auto *inkToolbar=makeToolbar(toolTabs);
    toolTabs->addTab(displayToolbar,QObject::tr("表示")); toolTabs->addTab(inkToolbar,QObject::tr("書き込み"));
    toolTabs->setStyleSheet("QTabBar::tab { min-height: 34px; min-width: 72px; padding: 2px 12px; }");
    readerLayout->addWidget(toolTabs); readerLayout->addWidget(view,1); stack->addWidget(reader);
    QObject::connect(navigation,&QTabBar::currentChanged,stack,[=](int index) { stack->setCurrentIndex(index); if (index==1) view->setFocus(); else library->setFocus(); });
    auto *modes=new QActionGroup(&window); modes->setExclusive(true);
    auto addMode=[&](const QString &name, ScoreView::DisplayMode mode, bool selected) {
        auto *action=viewMenu->addAction(name); action->setCheckable(true); action->setChecked(selected); modes->addAction(action);
        QObject::connect(action,&QAction::triggered,view,[view,mode] { view->setDisplayMode(mode); });
        displayToolbar->addAction(action);
        return action;
    };
    auto *singleMode=addMode(QObject::tr("1ページ"),ScoreView::DisplayMode::Single,true);
    auto *spreadMode=addMode(QObject::tr("見開き"),ScoreView::DisplayMode::TwoPages,false);
    auto *continuousMode=addMode(QObject::tr("縦スクロール"),ScoreView::DisplayMode::Continuous,false);
    for (auto *action : {reading,pen,highlighter,eraser,color,undo,redo}) { inkToolbar->addAction(action); editMenu->addAction(action); }
    auto *width=new QDoubleSpinBox(&window); width->setRange(0.1,2.0); width->setSingleStep(0.1); width->setDecimals(1); width->setValue(0.3); width->setSuffix(" %"); width->setToolTip(QObject::tr("ページ幅に対するペンの太さ")); width->setAccessibleName(QObject::tr("ペンの太さ")); width->setMinimumHeight(42); inkToolbar->addWidget(width);
    QObject::connect(width,qOverload<double>(&QDoubleSpinBox::valueChanged),view,[view](double value) { view->setPenWidth(value/100.0); });
    viewMenu->addSeparator();
    auto *zoomIn=viewMenu->addAction(QObject::tr("拡大"));
    auto *zoomOut=viewMenu->addAction(QObject::tr("縮小"));
    auto *fit=viewMenu->addAction(QObject::tr("画面に合わせる"));
    auto *full=viewMenu->addAction(QObject::tr("フルスクリーン")); full->setCheckable(true); window.fullscreenAction=full;
    displayToolbar->addSeparator(); displayToolbar->addAction(zoomOut); displayToolbar->addAction(zoomIn); displayToolbar->addAction(fit); displayToolbar->addAction(full);
    auto *autoAction=viewMenu->addAction(QObject::tr("自動スクロール")); autoAction->setCheckable(true); displayToolbar->addAction(autoAction);
    auto *speed=new QSpinBox(&window); speed->setRange(1,10); speed->setValue(4); speed->setPrefix(QObject::tr("速さ ")); speed->setMinimumHeight(42); speed->setAccessibleName(QObject::tr("自動スクロールの速さ")); speed->setToolTip(QObject::tr("自動スクロールの速さ")); displayToolbar->addWidget(speed);
    auto *autoScroll=new AutoScrollController(view,&window);
    autoScroll->onStopped=[autoAction] { autoAction->setChecked(false); };
    QObject::connect(speed,qOverload<int>(&QSpinBox::valueChanged),autoScroll,[=](int value) { autoScroll->setSpeed(value*10); });
    QObject::connect(autoAction,&QAction::toggled,autoScroll,[=](bool enabled) {
        if (!enabled) { autoScroll->stop(); return; }
        if (view->displayMode()!=ScoreView::DisplayMode::Continuous) continuousMode->trigger();
        autoScroll->start();
    });
    for (auto *action:{singleMode,spreadMode}) QObject::connect(action,&QAction::triggered,autoScroll,[=] { autoScroll->stop(); });
    QObject::connect(navigation,&QTabBar::currentChanged,autoScroll,[=](int index) { if (index==0) autoScroll->stop(); });
    auto *preferences=new QAction(QObject::tr("設定…"),&window); preferences->setMenuRole(QAction::PreferencesRole); fileMenu->addAction(preferences);
    auto *preferencesButton=new QToolButton(header); preferencesButton->setDefaultAction(preferences); preferencesButton->setToolButtonStyle(Qt::ToolButtonTextOnly); preferencesButton->setMinimumSize(80,42); headerLayout->addWidget(preferencesButton);
#ifdef SUPERSHEETS_ENABLE_PEER_SYNC
    auto *syncMenu=new QMenu(&window);
    auto *connectWeb=syncMenu->addAction(QObject::tr("Web版に接続…"));
    auto *sendWeb=syncMenu->addAction(QObject::tr("楽譜の原本をWeb版へ送る")); sendWeb->setToolTip(QObject::tr("手書き注釈は送信されません")); sendWeb->setEnabled(false);
    auto *disconnectWeb=syncMenu->addAction(QObject::tr("切断")); disconnectWeb->setEnabled(false);
    auto *syncButton=new QToolButton(header); syncButton->setText(QObject::tr("Web連携")); syncButton->setMinimumSize(90,42); syncButton->setPopupMode(QToolButton::InstantPopup); syncButton->setMenu(syncMenu); headerLayout->insertWidget(headerLayout->count()-1,syncButton);
    auto *syncStatus=new QLabel(QObject::tr("未接続"),header); headerLayout->insertWidget(headerLayout->count()-1,syncStatus);
    fileMenu->addSeparator(); fileMenu->addAction(connectWeb); fileMenu->addAction(sendWeb); fileMenu->addAction(disconnectWeb);
    QObject::connect(connectWeb,&QAction::triggered,&window,[=,&window] {
        bool ok=false; const QString id=QInputDialog::getText(&window,QObject::tr("Web版に接続"),QObject::tr("Web版に表示されたホストIDまたは接続URLを入力してください。\n接続後、楽譜とページを同期できます。"),QLineEdit::Normal,{},&ok);
        if (!ok) return; QString error; syncState->sharedFile.clear();
        if (!peer->connectTo(id,&error)) QMessageBox::warning(&window,QObject::tr("接続できません"),error);
    });
    QObject::connect(disconnectWeb,&QAction::triggered,peer,[=] { peer->disconnectPeer(); syncState->sharedFile.clear(); syncStatus->setText(QObject::tr("未接続")); });
    QObject::connect(peer,&PeerSync::statusChanged,&window,[=,&window](const QString &message) { syncStatus->setText(peer->isConnected()?QObject::tr("接続中"):QObject::tr("未接続")); window.statusBar()->showMessage(message,10000); });
    QObject::connect(peer,&PeerSync::progress,&window,[&window](const QString &message) { window.statusBar()->showMessage(message,5000); });
    QObject::connect(peer,&PeerSync::connectedChanged,&window,[=](bool connected) { connectWeb->setEnabled(!connected); disconnectWeb->setEnabled(connected); sendWeb->setEnabled(connected && view->pageCount()>0); if (!connected) syncState->sharedFile.clear(); syncStatus->setText(connected?QObject::tr("接続中"):QObject::tr("未接続")); });
#endif
    for (auto *bar:{pageToolbar,displayToolbar,inkToolbar}) for (auto *button:bar->findChildren<QToolButton*>()) button->setMinimumSize(58,42);
    auto *shortcuts=helpMenu->addAction(QObject::tr("キーボードショートカットの設定…"));
    helpMenu->addAction(updates);
    QSettings settings(QSettings::IniFormat,QSettings::UserScope,QStringLiteral("SuperSheets"),QStringLiteral("SuperSheetsNative"));
    auto *pressureAction=new QAction(QObject::tr("筆圧"),&window); pressureAction->setCheckable(true);
    pressureAction->setToolTip(QObject::tr("対応するペンの筆圧で線の太さを変えます"));
    pressureAction->setChecked(settings.value("ink/pressureEnabled",true).toBool()); view->setPressureEnabled(pressureAction->isChecked());
    inkToolbar->addAction(pressureAction); editMenu->addAction(pressureAction);
    if (auto *button=qobject_cast<QToolButton*>(inkToolbar->widgetForAction(pressureAction))) button->setMinimumSize(58,42);
    QObject::connect(pressureAction,&QAction::toggled,&window,[&settings,view,&window](bool enabled) {
        view->setPressureEnabled(enabled); settings.setValue("ink/pressureEnabled",enabled); settings.sync();
        if (settings.status()!=QSettings::NoError) QMessageBox::warning(&window,QObject::tr("保存エラー"),QObject::tr("筆圧設定を保存できませんでした。"));
    });
    auto applyShortcuts=[&] {
        const auto keys=loadShortcuts(settings); view->setNavigationKeys(keys);
        open->setShortcuts(keys.value("open")); undo->setShortcuts(keys.value("undo")); redo->setShortcuts(keys.value("redo")); full->setShortcuts(keys.value("fullscreen"));
    };
    applyShortcuts();
    auto showPreferences=[&] { showSettings(&window,settings,updates,applyShortcuts); };
    QObject::connect(preferences,&QAction::triggered,&window,showPreferences);
    QObject::connect(shortcuts,&QAction::triggered,&window,showPreferences);
    auto refresh=[=,&window] { pageNumber->blockSignals(true); pageNumber->setRange(view->pageCount()?1:0,view->pageCount()); pageNumber->setValue(view->currentPage()); pageNumber->blockSignals(false); pageTotal->setText(" / "+QString::number(view->pageCount())); prev->setEnabled(view->currentPage()>1); next->setEnabled(view->currentPage()+(view->displayMode()==ScoreView::DisplayMode::TwoPages ? 1 : 0)<view->pageCount()); exportAction->setEnabled(view->pageCount()>0); window.statusBar()->showMessage(view->pageCount() ? QObject::tr("ページ %1 / %2").arg(view->currentPage()).arg(view->pageCount()) : QObject::tr("PDFまたは画像を開いてください")); };
#ifdef SUPERSHEETS_ENABLE_PEER_SYNC
    view->onPageChanged=[=] { refresh(); sendWeb->setEnabled(peer->isConnected() && view->pageCount()>0); if (!syncState->remotePageChange && peer->isConnected() && !syncState->sharedFile.isEmpty() && view->filePath()==syncState->sharedFile && view->pageCount()>0) peer->sendPage(view->currentPage()-1,view->pageCount()); };
    QObject::connect(peer,&PeerSync::pageReceived,&window,[=](int page,int total) {
        if (syncState->sharedFile.isEmpty() || view->filePath()!=syncState->sharedFile || total!=view->pageCount()) return;
        QScopedValueRollback<bool> guard(syncState->remotePageChange,true); view->goToPage(page);
    });
    QObject::connect(peer,&PeerSync::fileSent,&window,[=](const QString &path) { syncState->sharedFile=QFileInfo(path).canonicalFilePath(); });
#else
    view->onPageChanged=refresh;
#endif
    refresh();
    const QString libraryRoot=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    Setlists setlists(libraryRoot+"/setlists.json"); QString setlistError; const bool setlistsReady=setlists.load(&setlistError);
    if (!setlistsReady) QTimer::singleShot(0,&window,[&window,setlistError] { QMessageBox::warning(&window,QObject::tr("セットリスト"),setlistError); });
    newList->setEnabled(setlistsReady);
    auto refreshListButtons=[=,&setlists] {
        const int row=library->currentRow(); const bool selected=row>=0; const bool inList=listChoice->currentIndex()>0;
        openButton->setEnabled(selected && QFileInfo::exists(library->currentItem()->data(Qt::UserRole).toString()));
        addToList->setEnabled(setlistsReady && selected && !setlists.names().isEmpty());
        manageList->setEnabled(setlistsReady && inList);
        removeFromList->setEnabled(setlistsReady && inList && selected);
        moveUp->setEnabled(setlistsReady && inList && row>0);
        moveDown->setEnabled(setlistsReady && inList && selected && row+1<library->count());
    };
    auto populateLibrary=[=,&setlists] {
        library->clear(); QDir dir(libraryRoot+"/library");
        const bool inList=listChoice->currentIndex()>0;
        const QStringList entries=inList?setlists.entries(listChoice->currentData().toString()):dir.entryList(QDir::Files,QDir::Name);
        for (const auto &name:entries) {
            if (name.size()<66 || name[64]!='-') continue;
            const QString path=dir.filePath(name); const bool missing=!QFileInfo::exists(path);
            auto *item=new QListWidgetItem(name.mid(65)+(missing?QObject::tr("（ファイルなし）"):QString()),library); item->setData(Qt::UserRole,path);
        }
        emptyHint->setText(inList?QObject::tr("このリストは空です。すべての楽譜から曲を追加できます。"):QObject::tr("楽譜をインポートするとここに表示されます。"));
        emptyHint->setVisible(library->count()==0); refreshListButtons();
    };
    auto openSelected=[=,&window] {
        if (!library->currentItem()) return;
        const QString path=library->currentItem()->data(Qt::UserRole).toString();
        if (!view->open(path)) QMessageBox::warning(&window,QObject::tr("エラー"),QObject::tr("楽譜を開けませんでした"));
        else { window.setWindowTitle(library->currentItem()->text()+" — SuperSheets Music Native"); navigation->setCurrentIndex(1); view->setFocus(); }
        refresh();
    };
    for (const auto &name:setlists.names()) listChoice->addItem(name,name);
    populateLibrary();
    QObject::connect(open,&QAction::triggered,&window,[=] { navigation->setCurrentIndex(0); library->setFocus(); });
    QObject::connect(exportAction,&QAction::triggered,&window,[=,&window] {
        QFileDialog dialog(&window,QObject::tr("書き込みをPDFで書き出し（楽譜は画像化されます）"));
        dialog.setAcceptMode(QFileDialog::AcceptSave); dialog.setNameFilter(QObject::tr("PDFファイル (*.pdf)")); dialog.setDefaultSuffix("pdf");
        dialog.selectFile(QObject::tr("書き込み済み楽譜.pdf"));
        if (dialog.exec()!=QDialog::Accepted || dialog.selectedFiles().isEmpty()) return;
        QString error; QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool success=view->exportPdf(dialog.selectedFiles().first(),&error);
        QApplication::restoreOverrideCursor();
        if (!success) QMessageBox::warning(&window,QObject::tr("PDFを書き出せません"),error);
        else window.statusBar()->showMessage(QObject::tr("PDFを書き出しました"),5000);
    });
    QObject::connect(library,&QListWidget::currentItemChanged,&window,[=](QListWidgetItem *) { refreshListButtons(); });
    QObject::connect(listChoice,qOverload<int>(&QComboBox::currentIndexChanged),&window,[=](int) { populateLibrary(); });
    QObject::connect(newList,&QPushButton::clicked,&window,[=,&window,&setlists] {
        bool ok=false; const QString name=QInputDialog::getText(&window,QObject::tr("セットリストを作成"),QObject::tr("リスト名"),QLineEdit::Normal,{},&ok).trimmed();
        if (!ok) return; QString error;
        if (!setlists.create(name,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        listChoice->addItem(name,name); listChoice->setCurrentIndex(listChoice->count()-1);
    });
    QObject::connect(renameList,&QAction::triggered,&window,[=,&window,&setlists] {
        if (listChoice->currentIndex()<1) return; const QString oldName=listChoice->currentData().toString(); bool ok=false;
        const QString name=QInputDialog::getText(&window,QObject::tr("リスト名を変更"),QObject::tr("リスト名"),QLineEdit::Normal,oldName,&ok).trimmed();
        if (!ok) return; QString error;
        if (!setlists.rename(oldName,name,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        const int index=listChoice->currentIndex(); listChoice->setItemText(index,name); listChoice->setItemData(index,name); populateLibrary();
    });
    QObject::connect(deleteList,&QAction::triggered,&window,[=,&window,&setlists] {
        if (listChoice->currentIndex()<1) return; const QString name=listChoice->currentData().toString();
        if (QMessageBox::question(&window,QObject::tr("リストを削除"),QObject::tr("「%1」を削除しますか？楽譜ファイルは残ります。").arg(name))!=QMessageBox::Yes) return;
        QString error; if (!setlists.removeList(name,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        listChoice->removeItem(listChoice->currentIndex()); listChoice->setCurrentIndex(0); populateLibrary();
    });
    QObject::connect(addToList,&QPushButton::clicked,&window,[=,&window,&setlists] {
        if (!library->currentItem()) return; bool ok=false;
        const QString name=QInputDialog::getItem(&window,QObject::tr("セットリストに追加"),QObject::tr("追加先"),setlists.names(),0,false,&ok);
        if (!ok) return; const QString entry=QFileInfo(library->currentItem()->data(Qt::UserRole).toString()).fileName(); QString error;
        if (!setlists.add(name,entry,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        listChoice->setCurrentIndex(listChoice->findData(name)); populateLibrary(); library->setCurrentRow(library->count()-1);
    });
    QObject::connect(removeFromList,&QPushButton::clicked,&window,[=,&window,&setlists] {
        const int row=library->currentRow(); QString error;
        if (!setlists.remove(listChoice->currentData().toString(),row,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        populateLibrary(); if (library->count()) library->setCurrentRow(qMin(row,library->count()-1));
    });
    auto moveItem=[=,&window,&setlists](int delta) {
        const int row=library->currentRow(), next=row+delta; QString error;
        if (!setlists.move(listChoice->currentData().toString(),row,next,&error)) { QMessageBox::warning(&window,QObject::tr("セットリスト"),error); return; }
        populateLibrary(); library->setCurrentRow(next);
    };
    QObject::connect(moveUp,&QPushButton::clicked,&window,[=] { moveItem(-1); });
    QObject::connect(moveDown,&QPushButton::clicked,&window,[=] { moveItem(1); });
    QObject::connect(library,&QListWidget::itemDoubleClicked,&window,[=](QListWidgetItem *) { openSelected(); });
    QObject::connect(openButton,&QPushButton::clicked,&window,openSelected);
    QObject::connect(importButton,&QPushButton::clicked,&window,[=,&window] {
        const QString source=QFileDialog::getOpenFileName(&window,QObject::tr("楽譜をインポート"),{},"Scores (*.pdf *.png *.jpg *.jpeg *.gif)");
        if (source.isEmpty()) return;
        QString error; const QString path=importScore(source,libraryRoot,&error);
        if (path.isEmpty()) { QMessageBox::warning(&window,QObject::tr("インポートできません"),error); return; }
        listChoice->setCurrentIndex(0); populateLibrary(); for (int i=0;i<library->count();++i) if (library->item(i)->data(Qt::UserRole).toString()==path) library->setCurrentRow(i);
        openSelected();
    });
#ifdef SUPERSHEETS_ENABLE_PEER_SYNC
    QObject::connect(sendWeb,&QAction::triggered,&window,[=,&window] {
        const QString path=view->filePath(), filename=QFileInfo(path).fileName(), suffix=QFileInfo(path).suffix().toLower();
        const QString name=filename.size()>65 && filename[64]=='-' ? filename.mid(65) : filename;
        const QString mime=suffix=="pdf"?QStringLiteral("application/pdf") : suffix=="png"?QStringLiteral("image/png") : (suffix=="jpg" || suffix=="jpeg")?QStringLiteral("image/jpeg") : suffix=="gif"?QStringLiteral("image/gif") : QString();
        QString error; if (!peer->sendFile(path,name,mime,&error)) QMessageBox::warning(&window,QObject::tr("送信できません"),error);
    });
    QObject::connect(peer,&PeerSync::fileReceived,&window,[=,&window](const QString &source,const QString &name,const QString &) {
        QString error; const QString path=importScore(source,libraryRoot,&error,name);
        if (path.isEmpty()) { QMessageBox::warning(&window,QObject::tr("楽譜を受信できません"),error); return; }
        QScopedValueRollback<bool> guard(syncState->remotePageChange,true);
        listChoice->setCurrentIndex(0); populateLibrary();
        for (int i=0;i<library->count();++i) if (library->item(i)->data(Qt::UserRole).toString()==path) { library->setCurrentRow(i); break; }
        openSelected(); if (view->filePath()==QFileInfo(path).canonicalFilePath()) syncState->sharedFile=view->filePath();
    });
#endif
    QObject::connect(prev,&QAction::triggered,[=] { view->changePage(-1); });
    QObject::connect(next,&QAction::triggered,[=] { view->changePage(1); });
    QObject::connect(pageNumber,qOverload<int>(&QSpinBox::valueChanged),view,[view](int n) { if (n>0) view->goToPage(n-1); });
    QObject::connect(reading,&QAction::triggered,view,[view] { view->setTool(ScoreView::Tool::View); });
    QObject::connect(pen,&QAction::triggered,view,[view] { view->setTool(ScoreView::Tool::Pen); });
    QObject::connect(highlighter,&QAction::triggered,view,[view] { view->setTool(ScoreView::Tool::Highlighter); });
    QObject::connect(eraser,&QAction::triggered,view,[view] { view->setTool(ScoreView::Tool::Eraser); });
    QObject::connect(color,&QAction::triggered,view,&ScoreView::chooseColor);
    QObject::connect(undo,&QAction::triggered,view,&ScoreView::undo);
    QObject::connect(redo,&QAction::triggered,view,&ScoreView::redo);
    QObject::connect(zoomIn,&QAction::triggered,view,[view] { view->setZoom(view->zoomFactor()*1.2); });
    QObject::connect(zoomOut,&QAction::triggered,view,[view] { view->setZoom(view->zoomFactor()/1.2); });
    QObject::connect(fit,&QAction::triggered,view,[view] { view->setZoom(1.0); });
    QObject::connect(full,&QAction::toggled,&window,[&window](bool enabled) { window.setWindowState(enabled ? window.windowState() | Qt::WindowFullScreen : window.windowState() & ~Qt::WindowFullScreen); });
    auto *escape=new QShortcut(QKeySequence(Qt::Key_Escape),&window); escape->setEnabled(false);
    QObject::connect(escape,&QShortcut::activated,&window,[&window] { window.showNormal(); });
    window.onFullscreenChanged=[=,&window](bool enabled) { header->setVisible(!enabled); pageToolbar->setVisible(!enabled); toolTabs->setVisible(!enabled); window.statusBar()->setVisible(!enabled); escape->setEnabled(enabled); };
    view->onTopTap=[=,&window] { if (window.isFullScreen()) { const bool show=!header->isVisible(); header->setVisible(show); pageToolbar->setVisible(show); toolTabs->setVisible(show); } };
    auto *network = new QNetworkAccessManager(&window);
    QObject::connect(updates,&QAction::triggered,&window,[network,updates,&window] {
        updates->setEnabled(false);
        QNetworkRequest request(QUrl("https://api.github.com/repos/LightMermaid668/SuperSheets-Music-Native/releases?per_page=30"));
        request.setRawHeader("User-Agent", "SuperSheetsNative/" SUPERSHEETS_VERSION);
        request.setRawHeader("Accept", "application/vnd.github+json");
        request.setTransferTimeout(10000);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        auto *reply=network->get(request);
        QObject::connect(reply,&QNetworkReply::finished,&window,[reply,updates,&window] {
            updates->setEnabled(true);
            QWidget *messageParent=QApplication::activeModalWidget(); if (!messageParent) messageParent=&window;
            const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error()!=QNetworkReply::NoError || status!=200 || reply->bytesAvailable()>1024*1024) {
                QMessageBox::warning(messageParent,QObject::tr("更新の確認"),QObject::tr("GitHubのリリースを確認できませんでした。通信状態をご確認ください。"));
            } else if (isNewerRelease(reply->readAll(), QStringLiteral(SUPERSHEETS_VERSION))) {
                if (QMessageBox::question(messageParent,QObject::tr("更新があります"),QObject::tr("新しいバージョンがあります。GitHubのダウンロードページを開きますか？")) == QMessageBox::Yes)
                    QDesktopServices::openUrl(QUrl("https://github.com/LightMermaid668/SuperSheets-Music-Native/releases"));
            } else {
                QMessageBox::information(messageParent,QObject::tr("更新の確認"),QObject::tr("新しいバージョンはありません。"));
            }
            reply->deleteLater();
        });
    });
    window.resize(1000,800); window.show();
    // The deployed application must be able to create a window and enter the event loop.
    if (app.arguments().contains("--smoke-test")) QTimer::singleShot(250, &app, &QApplication::quit);
    return app.exec();
}
#endif
