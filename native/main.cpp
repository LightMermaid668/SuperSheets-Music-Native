#include <QApplication>
#include <QAbstractScrollArea>
#include <QActionGroup>
#include <QColorDialog>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDir>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QMenuBar>
#include <QPainter>
#include <QPdfDocument>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QTimer>
#include <QToolBar>
#include <QStyle>
#include <QVersionNumber>
#include <QVBoxLayout>
#include <QWidget>
#include <QtMath>
#include <functional>

struct Stroke { QColor color; QVector<QPointF> points; };

class ScoreView : public QAbstractScrollArea {
public:
    enum class DisplayMode { Single, TwoPages, Continuous };
private:
    QPdfDocument pdf;
    QImage original;
    QMap<int, QImage> rendered;
    QVector<QRectF> pageRects;
    QVector<QSizeF> pageSizes;
    QMap<int, QVector<Stroke>> pages;
    QString storage, storageRoot;
    int page = 0, count = 0;
    bool drawing = false, penEnabled = false, dirty = false;
    int drawingPage = -1, activePage = 0;
    DisplayMode mode = DisplayMode::Single;
    double zoom = 1.0;
    bool rebuilding = false;
    QColor color = Qt::red;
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
                strokes.append(QJsonObject{{"color", s.color.name()}, {"points", points}});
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
    void beginStroke(const QPointF &pos) {
        int hit=pageAt(pos);
        if (!count || !penEnabled || hit<0) return;
        drawing=true; drawingPage=hit; activePage=hit; dirty=true;
        pages[hit].append(Stroke{color,{normalized(pos,hit)}}); viewport()->update();
    }
    void moveStroke(const QPointF &pos) {
        if (!drawing || drawingPage<0) return;
        pages[drawingPage].last().points.append(normalized(pos,drawingPage)); viewport()->update();
    }
    void endStroke() { if (drawing) { drawing=false; drawingPage=-1; save(); } }
protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (count && (event->modifiers()==Qt::NoModifier || event->modifiers()==Qt::ShiftModifier)) {
            switch (event->key()) {
            case Qt::Key_Left: case Qt::Key_Up: case Qt::Key_PageUp: changePage(-1); break;
            case Qt::Key_Right: case Qt::Key_Down: case Qt::Key_PageDown: case Qt::Key_Space: changePage(1); break;
            case Qt::Key_Home: goToPage(0); break;
            case Qt::Key_End: goToPage(count-1); break;
            case Qt::Key_Plus: case Qt::Key_Equal: setZoom(zoom*1.2); break;
            case Qt::Key_Minus: setZoom(zoom/1.2); break;
            default: QAbstractScrollArea::keyPressEvent(event); return;
            }
            event->accept(); return;
        }
        QAbstractScrollArea::keyPressEvent(event);
    }
    bool viewportEvent(QEvent *event) override {
        if (event->type()==QEvent::TabletPress || event->type()==QEvent::TabletMove || event->type()==QEvent::TabletRelease) {
            tabletEvent(static_cast<QTabletEvent*>(event));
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
            p.drawText(QRectF(0,center.y()+40,viewport()->width(),28),Qt::AlignCenter,tr("「開く」からPDFまたは画像を選択してください"));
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
            for (const auto &stroke : pages.value(i)) {
                p.setPen(QPen(stroke.color, qMax(1.0, rect.width()*0.003), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                auto map = [&rect](const QPointF &pt) { return rect.topLeft() + QPointF(pt.x()*rect.width(), pt.y()*rect.height()); };
                if (stroke.points.size()==1) p.drawPoint(map(stroke.points.first()));
                for (int j=1;j<stroke.points.size();++j) p.drawLine(map(stroke.points[j-1]),map(stroke.points[j]));
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button()==Qt::LeftButton) beginStroke(e->position());
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        moveStroke(e->position());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button()==Qt::LeftButton) endStroke();
    }
    void tabletEvent(QTabletEvent *e) override {
        if (!count || !penEnabled) { e->ignore(); return; }
        if (e->type()==QEvent::TabletPress) beginStroke(e->position());
        else if (e->type()==QEvent::TabletMove && drawing) moveStroke(e->position());
        else if (e->type()==QEvent::TabletRelease && drawing) endStroke();
        else { e->ignore(); return; }
        e->accept();
    }
public:
    std::function<void()> onPageChanged;
    explicit ScoreView(QWidget *parent=nullptr, const QString &root={}) : QAbstractScrollArea(parent), storageRoot(root) {
        setMinimumSize(200,200);
        setFocusPolicy(Qt::StrongFocus);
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
        pdf.close(); original = {}; rendered.clear(); pageRects.clear(); pageSizes.clear(); count = 0; page = 0; activePage=0; pages.clear(); storage.clear(); viewport()->update();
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
                    for (const auto &point:o.value("points").toArray()) { auto a=point.toArray(); if (a.size()==2) s.points.append(QPointF(a[0].toDouble(),a[1].toDouble())); }
                    if (!s.points.isEmpty()) pages[n].append(s);
                }
            }
        }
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
    void setPen(bool on) { if (!on && drawing) endStroke(); penEnabled=on; viewport()->setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor); }
    void chooseColor() { QColor c=QColorDialog::getColor(color,this); if (c.isValid()) color=c; }
    void undo() { if (!pages[activePage].isEmpty()) { pages[activePage].removeLast(); dirty=true; save(); viewport()->update(); } }
    bool flush() { drawing=false; drawingPage=-1; return save(); }
};

class MainWindow : public QMainWindow {
public:
    ScoreView *view = nullptr;
    QAction *fullscreenAction = nullptr;
protected:
    void changeEvent(QEvent *event) override {
        QMainWindow::changeEvent(event);
        if (event->type()==QEvent::WindowStateChange && fullscreenAction) {
            const QSignalBlocker blocker(fullscreenAction);
            fullscreenAction->setChecked(isFullScreen());
        }
    }
    void closeEvent(QCloseEvent *event) override {
        if (view && !view->flush()) { event->ignore(); return; }
        QMainWindow::closeEvent(event);
    }
};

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

#ifndef SUPERSHEETS_TEST
int main(int argc, char **argv) {
    QApplication app(argc,argv); app.setApplicationName("SuperSheetsNative");
    app.setWindowIcon(QIcon(":/icons/android-chrome-512x512.png"));
    MainWindow window; window.setWindowTitle("SuperSheets Music Native");
    auto *view=new ScoreView; window.view=view; window.setCentralWidget(view);
    auto *toolbar=window.addToolBar(QObject::tr("楽譜"));
    toolbar->setObjectName("scoreToolbar"); toolbar->setMovable(false); toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *fileMenu=window.menuBar()->addMenu(QObject::tr("ファイル"));
    auto *viewMenu=window.menuBar()->addMenu(QObject::tr("表示"));
    auto *editMenu=window.menuBar()->addMenu(QObject::tr("書き込み"));
    auto *helpMenu=window.menuBar()->addMenu(QObject::tr("ヘルプ"));
    auto makeAction=[&window](const QString &text, QStyle::StandardPixmap icon) { return new QAction(window.style()->standardIcon(icon),text,&window); };
    auto *open=makeAction(QObject::tr("開く"),QStyle::SP_DialogOpenButton); open->setShortcut(QKeySequence::Open);
    auto *prev=makeAction(QObject::tr("前"),QStyle::SP_ArrowBack); prev->setToolTip(QObject::tr("前のページ（← / ↑ / PageUp）"));
    auto *next=makeAction(QObject::tr("次"),QStyle::SP_ArrowForward); next->setToolTip(QObject::tr("次のページ（→ / ↓ / PageDown / Space）"));
    auto *pen=new QAction(QObject::tr("ペン"),&window); pen->setCheckable(true);
    auto *color=new QAction(QObject::tr("ペンの色"),&window);
    auto *undo=new QAction(QObject::tr("書き込みを取り消す"),&window); undo->setShortcut(QKeySequence::Undo);
    auto *updates=new QAction(QObject::tr("更新を確認"),&window);
    auto *pageNumber=new QSpinBox(&window); pageNumber->setRange(0,0); pageNumber->setPrefix(QObject::tr("ページ "));
    pageNumber->setAccessibleName(QObject::tr("表示ページ"));
    auto *pageTotal=new QLabel(" / 0",&window);
    fileMenu->addAction(open);
    auto *quit=fileMenu->addAction(QObject::tr("終了")); quit->setMenuRole(QAction::QuitRole); quit->setShortcut(QKeySequence::Quit);
    QObject::connect(quit,&QAction::triggered,&window,&QWidget::close);
    toolbar->addAction(open); toolbar->addSeparator();
    toolbar->addAction(prev); toolbar->addWidget(pageNumber); toolbar->addWidget(pageTotal); toolbar->addAction(next); toolbar->addSeparator();
    auto *modes=new QActionGroup(&window); modes->setExclusive(true);
    auto addMode=[&](const QString &name, ScoreView::DisplayMode mode, bool selected) {
        auto *action=viewMenu->addAction(name); action->setCheckable(true); action->setChecked(selected); modes->addAction(action);
        QObject::connect(action,&QAction::triggered,view,[view,mode] { view->setDisplayMode(mode); });
        toolbar->addAction(action);
    };
    addMode(QObject::tr("1ページ"),ScoreView::DisplayMode::Single,true);
    addMode(QObject::tr("見開き"),ScoreView::DisplayMode::TwoPages,false);
    addMode(QObject::tr("縦スクロール"),ScoreView::DisplayMode::Continuous,false);
    toolbar->addSeparator(); toolbar->addAction(pen); toolbar->addAction(color); toolbar->addAction(undo);
    editMenu->addAction(pen); editMenu->addAction(color); editMenu->addAction(undo);
    viewMenu->addSeparator();
    auto *zoomIn=viewMenu->addAction(QObject::tr("拡大")); zoomIn->setShortcut(QKeySequence::ZoomIn);
    auto *zoomOut=viewMenu->addAction(QObject::tr("縮小")); zoomOut->setShortcut(QKeySequence::ZoomOut);
    auto *fit=viewMenu->addAction(QObject::tr("画面に合わせる"));
    auto *full=viewMenu->addAction(QObject::tr("フルスクリーン")); full->setCheckable(true); window.fullscreenAction=full;
#ifdef Q_OS_MACOS
    full->setShortcuts({QKeySequence(Qt::CTRL | Qt::META | Qt::Key_F),QKeySequence(Qt::Key_F11)});
#else
    full->setShortcut(QKeySequence(Qt::Key_F11));
#endif
    auto *shortcuts=helpMenu->addAction(QObject::tr("キーボードショートカット")); shortcuts->setShortcut(QKeySequence::HelpContents);
    helpMenu->addAction(updates);
    QObject::connect(shortcuts,&QAction::triggered,&window,[&window] {
        QMessageBox::information(&window,QObject::tr("キーボードショートカット"),
            QObject::tr("楽譜をクリックしてから操作できます。\n\n前のページ: ← / ↑ / PageUp\n次のページ: → / ↓ / PageDown / Space\n最初 / 最後: Home / End\n拡大: + / =　縮小: -\n\nF11: フルスクリーン\n標準の開く・元に戻す操作も利用できます。"));
    });
    auto refresh=[=,&window] { pageNumber->blockSignals(true); pageNumber->setRange(view->pageCount()?1:0,view->pageCount()); pageNumber->setValue(view->currentPage()); pageNumber->blockSignals(false); pageTotal->setText(" / "+QString::number(view->pageCount())); prev->setEnabled(view->currentPage()>1); next->setEnabled(view->currentPage()+(view->displayMode()==ScoreView::DisplayMode::TwoPages ? 1 : 0)<view->pageCount()); window.statusBar()->showMessage(view->pageCount() ? QObject::tr("ページ %1 / %2").arg(view->currentPage()).arg(view->pageCount()) : QObject::tr("PDFまたは画像を開いてください")); };
    view->onPageChanged=refresh; refresh();
    QObject::connect(open,&QAction::triggered,[=, &window] { QString path=QFileDialog::getOpenFileName(&window,QObject::tr("楽譜を開く"),{},"Scores (*.pdf *.png *.jpg *.jpeg *.gif)"); if (!path.isEmpty()) { if (!view->open(path)) QMessageBox::warning(&window,QObject::tr("エラー"),QObject::tr("楽譜を開けませんでした")); else { window.setWindowTitle(QFileInfo(path).fileName()+" — SuperSheets Music Native"); view->setFocus(); } } refresh(); });
    QObject::connect(prev,&QAction::triggered,[=] { view->changePage(-1); });
    QObject::connect(next,&QAction::triggered,[=] { view->changePage(1); });
    QObject::connect(pageNumber,qOverload<int>(&QSpinBox::valueChanged),view,[view](int n) { if (n>0) view->goToPage(n-1); });
    QObject::connect(pen,&QAction::toggled,view,&ScoreView::setPen);
    QObject::connect(color,&QAction::triggered,view,&ScoreView::chooseColor);
    QObject::connect(undo,&QAction::triggered,view,&ScoreView::undo);
    QObject::connect(zoomIn,&QAction::triggered,view,[view] { view->setZoom(view->zoomFactor()*1.2); });
    QObject::connect(zoomOut,&QAction::triggered,view,[view] { view->setZoom(view->zoomFactor()/1.2); });
    QObject::connect(fit,&QAction::triggered,view,[view] { view->setZoom(1.0); });
    QObject::connect(full,&QAction::toggled,&window,[&window](bool enabled) { window.setWindowState(enabled ? window.windowState() | Qt::WindowFullScreen : window.windowState() & ~Qt::WindowFullScreen); });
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
            const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error()!=QNetworkReply::NoError || status!=200 || reply->bytesAvailable()>1024*1024) {
                QMessageBox::warning(&window,QObject::tr("更新の確認"),QObject::tr("GitHubのリリースを確認できませんでした。通信状態をご確認ください。"));
            } else if (isNewerRelease(reply->readAll(), QStringLiteral(SUPERSHEETS_VERSION))) {
                if (QMessageBox::question(&window,QObject::tr("更新があります"),QObject::tr("新しいバージョンがあります。GitHubのダウンロードページを開きますか？")) == QMessageBox::Yes)
                    QDesktopServices::openUrl(QUrl("https://github.com/LightMermaid668/SuperSheets-Music-Native/releases"));
            } else {
                QMessageBox::information(&window,QObject::tr("更新の確認"),QObject::tr("新しいバージョンはありません。"));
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
