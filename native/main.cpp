#include <QApplication>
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
#include <QLabel>
#include <QMainWindow>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPdfDocument>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QTimer>
#include <QVersionNumber>
#include <QVBoxLayout>
#include <QWidget>

struct Stroke { QColor color; QVector<QPointF> points; };

class ScoreView : public QWidget {
    QPdfDocument pdf;
    QImage original, rendered;
    QMap<int, QVector<Stroke>> pages;
    QString storage, storageRoot;
    int page = 0, count = 0;
    bool drawing = false, penEnabled = false, dirty = false;
    QColor color = Qt::red;
    QRectF pageRect;
    QPointF normalized(const QPointF &p) const {
        return QPointF(qBound(0.0, (p.x()-pageRect.left())/pageRect.width(), 1.0),
                       qBound(0.0, (p.y()-pageRect.top())/pageRect.height(), 1.0));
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
        if (!count) { rendered = {}; update(); return; }
        QSizeF sz = pdf.status() == QPdfDocument::Status::Ready ? pdf.pagePointSize(page) : QSizeF(original.size());
        QSize target = sz.scaled(size(), Qt::KeepAspectRatio).toSize();
        if (target.isEmpty()) return;
        const qreal ratio = devicePixelRatioF();
        if (pdf.status() == QPdfDocument::Status::Ready) rendered = pdf.render(page, (QSizeF(target) * ratio).toSize());
        else rendered = original.scaled((QSizeF(target) * ratio).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        rendered.setDevicePixelRatio(ratio);
        pageRect = QRectF(QPointF((width()-target.width())/2.0, (height()-target.height())/2.0), QSizeF(target));
        update();
    }
protected:
    void resizeEvent(QResizeEvent *e) override { QWidget::resizeEvent(e); renderPage(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.fillRect(rect(), QColor("#202020"));
        if (rendered.isNull()) return;
        p.drawImage(pageRect, rendered);
        p.setRenderHint(QPainter::Antialiasing);
        for (const auto &stroke : pages.value(page)) {
            p.setPen(QPen(stroke.color, qMax(1.0, pageRect.width()*0.003), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            auto map = [this](const QPointF &pt) { return pageRect.topLeft() + QPointF(pt.x()*pageRect.width(), pt.y()*pageRect.height()); };
            if (stroke.points.size() == 1) p.drawPoint(map(stroke.points.first()));
            for (int i=1; i<stroke.points.size(); ++i) p.drawLine(map(stroke.points[i-1]), map(stroke.points[i]));
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (!count || !penEnabled || e->button()!=Qt::LeftButton || !pageRect.contains(e->position())) return;
        drawing=true; dirty=true; pages[page].append(Stroke{color,{normalized(e->position())}}); update();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!drawing) return;
        pages[page].last().points.append(normalized(e->position())); update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (drawing && e->button()==Qt::LeftButton) { drawing=false; save(); }
    }
    void tabletEvent(QTabletEvent *e) override {
        if (!count || !penEnabled) { e->ignore(); return; }
        if (e->type() == QEvent::TabletPress && pageRect.contains(e->position())) {
            drawing = true;
            dirty = true;
            pages[page].append(Stroke{color, {normalized(e->position())}});
        } else if (e->type() == QEvent::TabletMove && drawing) {
            pages[page].last().points.append(normalized(e->position()));
        } else if (e->type() == QEvent::TabletRelease && drawing) {
            drawing = false;
            save();
        } else { e->ignore(); return; }
        update();
        e->accept();
    }
public:
    explicit ScoreView(QWidget *parent=nullptr, const QString &root={}) : QWidget(parent), storageRoot(root) { setMinimumSize(200,200); }
    bool open(const QString &path) {
        if (!save()) return false;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        QCryptographicHash hash(QCryptographicHash::Sha256);
        if (!hash.addData(&f)) return false;
        const QString id = QString::fromLatin1(hash.result().toHex());
        if (drawing) { drawing = false; save(); }
        pdf.close(); original = {}; rendered = {}; pageRect = {}; count = 0; page = 0; pages.clear(); storage.clear(); update();
        if (QFileInfo(path).suffix().compare("pdf", Qt::CaseInsensitive)==0) {
            if (pdf.load(path) != QPdfDocument::Error::None || pdf.pageCount()==0) return false;
            count = pdf.pageCount();
        } else {
            QImageReader reader(path); reader.setAutoTransform(true); original = reader.read();
            if (original.isNull()) return false;
            count=1;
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
        renderPage(); return true;
    }
    void changePage(int delta) { if (!count) return; drawing=false; if (!save()) return; page=qBound(0,page+delta,count-1); renderPage(); }
    int currentPage() const { return count ? page+1 : 0; }
    int pageCount() const { return count; }
    void setPen(bool on) { if (!on && drawing) { drawing=false; save(); } penEnabled=on; setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor); }
    void chooseColor() { QColor c=QColorDialog::getColor(color,this); if (c.isValid()) color=c; }
    void undo() { if (!pages[page].isEmpty()) { pages[page].removeLast(); dirty=true; save(); update(); } }
    bool flush() { drawing=false; return save(); }
};

class MainWindow : public QMainWindow {
public:
    ScoreView *view = nullptr;
protected:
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
    MainWindow window; window.setWindowTitle("SuperSheets Music Native");
    auto *central=new QWidget; auto *layout=new QVBoxLayout(central); auto *bar=new QHBoxLayout;
    auto *open=new QPushButton(QObject::tr("開く")); auto *prev=new QPushButton(QObject::tr("前")); auto *next=new QPushButton(QObject::tr("次"));
    auto *label=new QLabel("0 / 0"); auto *pen=new QPushButton(QObject::tr("ペン")); pen->setCheckable(true);
    auto *color=new QPushButton(QObject::tr("色")); auto *undo=new QPushButton(QObject::tr("元に戻す"));
    auto *updates=new QPushButton(QObject::tr("更新を確認"));
    for (QWidget *w : QList<QWidget*>{open,prev,next,label,pen,color,undo,updates}) bar->addWidget(w);
    auto *view=new ScoreView; window.view=view; layout->addLayout(bar); layout->addWidget(view,1); window.setCentralWidget(central);
    auto refresh=[=] { label->setText(QString::number(view->currentPage())+" / "+QString::number(view->pageCount())); };
    QObject::connect(open,&QPushButton::clicked,[=, &window] { QString path=QFileDialog::getOpenFileName(&window,QObject::tr("楽譜を開く"),{},"Scores (*.pdf *.png *.jpg *.jpeg *.gif)"); if (!path.isEmpty() && !view->open(path)) QMessageBox::warning(&window,QObject::tr("エラー"),QObject::tr("楽譜を開けませんでした")); refresh(); });
    QObject::connect(prev,&QPushButton::clicked,[=] { view->changePage(-1); refresh(); });
    QObject::connect(next,&QPushButton::clicked,[=] { view->changePage(1); refresh(); });
    QObject::connect(pen,&QPushButton::toggled,view,&ScoreView::setPen);
    QObject::connect(color,&QPushButton::clicked,view,&ScoreView::chooseColor);
    QObject::connect(undo,&QPushButton::clicked,view,&ScoreView::undo);
    auto *network = new QNetworkAccessManager(&window);
    QObject::connect(updates,&QPushButton::clicked,&window,[network,updates,&window] {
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
