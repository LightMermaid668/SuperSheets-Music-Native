#define SUPERSHEETS_TEST
#include "main.cpp"
#include "peer_binarypack.h"
#include <QPdfWriter>
#include <QProxyStyle>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QtTest>
#include <limits>

class NativeTests : public QObject {
    Q_OBJECT
private slots:
    void imageInkPersists();
    void pdfPages();
    void pageTurnMotion();
    void spreadNavigation();
    void smoothInk();
    void tabletPressure();
    void importAndTools();
    void touchNavigation();
    void shortcutSettings();
    void exportPdf();
    void autoScroll();
    void scoreShelf();
    void setlists();
    void peerBinaryPack();
    void versions();
};

void NativeTests::tabletPressure() {
    QImage painted(400,400,QImage::Format_ARGB32); painted.fill(Qt::white);
    Stroke stroke{Qt::red,{{0.1,0.5},{0.5,0.5},{0.9,0.5}},0.08,{0.0,0.5,1.0}};
    { QPainter painter(&painted); paintInk(painter,{stroke},QRectF(0,0,400,400)); }
    auto inkHeight=[&](int x) { int height=0; for (int y=170;y<230;++y) { const QColor c=painted.pixelColor(x,y); if (c.red()>180 && c.green()<100 && c.blue()<100) ++height; } return height; };
    QVERIFY(inkHeight(100)>0); QVERIFY(inkHeight(300)>inkHeight(100)+5);
    QImage crossing(400,400,QImage::Format_ARGB32); crossing.fill(Qt::white);
    Stroke loop{Qt::red,{{0.1,0.5},{0.9,0.5},{0.1,0.5},{0.9,0.5}},0.04,{1,1,1,1}};
    { QPainter painter(&crossing); paintInk(painter,{loop},QRectF(0,0,400,400)); }
    const QColor center=crossing.pixelColor(200,200); QVERIFY(center.red()>180 && center.green()<100 && center.blue()<100);
    QImage figure(400,400,QImage::Format_ARGB32); figure.fill(Qt::white);
    Stroke figureStroke{Qt::red,{{0.1,0.1},{0.9,0.9},{0.1,0.9},{0.9,0.1}},0.04,{1,1,1,1}};
    { QPainter painter(&figure); paintInk(painter,{figureStroke},QRectF(0,0,400,400)); }
    const auto centerline=inkPath(figureStroke.points,QRectF(0,0,400,400));
    for (int i=0;i<=100;++i) { const QPoint p=centerline.pointAtPercent(i/100.0).toPoint(); const QColor c=figure.pixelColor(p); QVERIFY(c.red()>180 && c.green()<120 && c.blue()<120); }
    QTemporaryDir dir; QVERIFY(dir.isValid()); const QString path=dir.filePath("score.png");
    QImage image(200,200,QImage::Format_RGB32); image.fill(Qt::white); QVERIFY(image.save(path));
    ScoreView view(nullptr,dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(path)); view.setPen(true);
    const auto pointDevice=QPointingDevice::primaryPointingDevice();
    QTabletEvent press(QEvent::TabletPress,pointDevice,QPointF(100,200),QPointF(100,200),0.2,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::LeftButton);
    QTabletEvent move(QEvent::TabletMove,pointDevice,QPointF(200,200),QPointF(200,200),0.6,0,0,0,0,0,Qt::NoModifier,Qt::NoButton,Qt::LeftButton);
    QTabletEvent release(QEvent::TabletRelease,pointDevice,QPointF(300,200),QPointF(300,200),0.9,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::NoButton);
    QCoreApplication::sendEvent(view.viewport(),&press); QCoreApplication::sendEvent(view.viewport(),&move); QCoreApplication::sendEvent(view.viewport(),&release);
    QFile file(path); QVERIFY(file.open(QIODevice::ReadOnly)); QCryptographicHash hash(QCryptographicHash::Sha256); QVERIFY(hash.addData(&file));
    QFile annotations(dir.filePath("annotations/"+QString::fromLatin1(hash.result().toHex())+".json")); QVERIFY(annotations.open(QIODevice::ReadOnly));
    const auto first=QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray().first().toObject(); annotations.close();
    const auto pressures=first.value("pressures").toArray(); QCOMPARE(pressures.size(),3); QVERIFY(qAbs(pressures[0].toDouble()-0.2)<0.001); QVERIFY(qAbs(pressures[2].toDouble()-0.9)<0.001);
    ScoreView reloaded(nullptr,dir.path()); reloaded.resize(400,400); reloaded.show(); QVERIFY(reloaded.open(path)); reloaded.setPen(true);
    QTest::mouseClick(reloaded.viewport(),Qt::LeftButton,Qt::NoModifier,QPoint(100,100));
    QVERIFY(annotations.open(QIODevice::ReadOnly)); const auto saved=QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray();
    QCOMPARE(saved.first().toObject().value("pressures").toArray(),pressures); QCOMPARE(saved.size(),2); annotations.close();
    reloaded.setPressureEnabled(false);
    QTabletEvent flatPress(QEvent::TabletPress,pointDevice,QPointF(130,250),QPointF(130,250),0.2,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::LeftButton);
    QTabletEvent flatRelease(QEvent::TabletRelease,pointDevice,QPointF(260,250),QPointF(260,250),0.9,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::NoButton);
    QCoreApplication::sendEvent(reloaded.viewport(),&flatPress); QCoreApplication::sendEvent(reloaded.viewport(),&flatRelease);
    QVERIFY(annotations.open(QIODevice::ReadOnly)); const auto after=QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray();
    QCOMPARE(after.size(),3); QVERIFY(!after.last().toObject().contains("pressures"));
}

void NativeTests::peerBinaryPack() {
    using namespace PeerBinaryPack;
    const QList<QPair<QByteArray,QVariantMap>> examples{
        {"83b474797065bb706167652d6368616e6765b970616765496e64657802ba746f74616c50616765730c",{{"type","page-change"},{"pageIndex",qint64(2)},{"totalPages",qint64(12)}}},
        {"82b474797065ba66696c652d6368756e6bb56368756e6ba500017f80ff",{{"type","file-chunk"},{"chunk",QByteArray::fromHex("00017f80ff")}}},
        {"84b474797065ba66696c652d7374617274b866696c654e616d65bae6a5bde8ad9c2e706466b866696c6554797065bf6170706c69636174696f6e2f706466b9746f74616c53697a65ce00010000",{{"type","file-start"},{"fileName",QString::fromUtf8("楽譜.pdf")},{"fileType","application/pdf"},{"totalSize",qint64(65536)}}},
        {"84b474797065b9766965772d73796e63b970616765496e64657800b77363726f6c6c59cb405f600000000000bf69734c616e6473636170654d6f6465c3",{{"type","view-sync"},{"pageIndex",qint64(0)},{"scrollY",125.5},{"isLandscapeMode",true}}}
    };
    const QList<QByteArray> jsEncoded{
        "83b970616765496e64657802ba746f74616c50616765730cb474797065bb706167652d6368616e6765",
        "82b56368756e6ba500017f80ffb474797065ba66696c652d6368756e6b",
        "84b866696c654e616d65bae6a5bde8ad9c2e706466b866696c6554797065bf6170706c69636174696f6e2f706466b9746f74616c53697a65ce00010000b474797065ba66696c652d7374617274",
        "84bf69734c616e6473636170654d6f6465c3b970616765496e64657800b77363726f6c6c59cb405f600000000000b474797065b9766965772d73796e63"
    };
    Encoder encoder; Decoder decoder; QString error;
    for (int i=0;i<examples.size();++i) {
        const auto &entry=examples[i];
        QVariant decoded; QVERIFY2(decoder.unpack(QByteArray::fromHex(entry.first),&decoded,&error),qPrintable(error)); QCOMPARE(decoded.toMap(),entry.second);
        QByteArray encoded; QVERIFY2(encoder.pack(entry.second,&encoded,&error),qPrintable(error));
        QCOMPARE(encoded.toHex(),jsEncoded[i]);
        QVariant again; QVERIFY2(decoder.unpack(encoded,&again,&error),qPrintable(error)); QCOMPARE(again.toMap(),entry.second);
    }
    QVariant decoded;
    for (const QByteArray invalid : {QByteArray::fromHex("d9ffffffff"),QByteArray::fromHex("81b3616263"),QByteArray::fromHex("b2c0af"),QByteArray::fromHex("0102"),QByteArray::fromHex("caff800000")}) QVERIFY(!decoder.unpack(invalid,&decoded,&error));
    QByteArray encoded; QVERIFY(!encoder.pack(QVariant::fromValue(std::numeric_limits<double>::infinity()),&encoded,&error));
    Reassembler assembler; QVariantMap received;
    const auto frame0=QByteArray::fromHex("84ba5f5f706565724461746107b16e00b5746f74616c02b464617461da001483b474797065bb706167652d6368616e6765b970");
    const auto frame1=QByteArray::fromHex("84ba5f5f706565724461746107b16e01b5746f74616c02b464617461da0015616765496e64657802ba746f74616c50616765730c");
    QCOMPARE(assembler.receive(frame1,&received,&error),Reassembler::Result::Pending);
    QCOMPARE(assembler.receive(frame0,&received,&error),Reassembler::Result::Ready);
    QCOMPARE(received,examples.first().second);
    QCOMPARE(assembler.receive(frame0,&received,&error),Reassembler::Result::Pending);
    QCOMPARE(assembler.receive(frame0,&received,&error),Reassembler::Result::Error);
    QVariantMap big{{"type","file-chunk"},{"chunk",QByteArray(65536,'z')}}; QList<QByteArray> packets;
    QVERIFY2(frames(big,9,&packets,&error),qPrintable(error)); QVERIFY(packets.size()>1);
    for (int i=0;i<packets.size();++i)
        QCOMPARE(assembler.receive(packets[i],&received,&error),i+1==packets.size()?Reassembler::Result::Ready:Reassembler::Result::Pending);
    QCOMPARE(received,big);
    QVariantMap invalidChunk{{"__peerData",1},{"n",0},{"total",100000},{"data",QByteArray("x")}};
    QVERIFY(encoder.pack(invalidChunk,&encoded,&error)); QCOMPARE(assembler.receive(encoded,&received,&error),Reassembler::Result::Error);
}

void NativeTests::scoreShelf() {
    const QString a=QString(64,'f')+"-Bach.pdf", b=QString(64,'a')+"-Elgar.pdf";
    QStringList entries{b,a};
    sortScores(entries,{});
    QCOMPARE(entries,QStringList({a,b}));
    sortScores(entries,{b});
    QCOMPARE(entries,QStringList({b,a}));

    QWidget host;
    auto *shelf=createScoreShelf(&host);
    shelf->resize(600,480);
    shelf->addItems({"Bach.pdf","Elgar.pdf",QString(130,'X')+".jpg"});
    shelf->item(2)->setData(ScoreCover::Missing,true);
    host.show(); shelf->doItemsLayout();
    QCOMPARE(shelf->viewMode(),QListView::IconMode);
    QVERIFY(!shelf->accessibleName().isEmpty());
    QVERIFY(shelf->visualItemRect(shelf->item(0)).width()>=150);
    QVERIFY(shelf->visualItemRect(shelf->item(0)).height()>=200);
    shelf->setCurrentRow(0);
    QCOMPARE(filterScores(shelf,"ELGAR"),1);
    QCOMPARE(shelf->currentRow(),-1);
    QVERIFY(shelf->item(0)->isHidden());
    QVERIFY(!shelf->item(1)->isHidden());
    QCOMPARE(filterScores(shelf,""),3);
    QCOMPARE(shelf->item(1)->text(),QString("Elgar.pdf"));
    shelf->setCurrentRow(1);
    QSignalSpy activated(shelf,&QListWidget::itemActivated);
    QTest::keyClick(shelf,Qt::Key_Return);
    QCOMPARE(activated.count(),1);
    QTest::keyClick(shelf,Qt::Key_Enter,Qt::KeypadModifier);
    QCOMPARE(activated.count(),2);
    QTest::keyClick(shelf,Qt::Key_Return);
    QCOMPARE(activated.count(),3);
    shelf->setCurrentRow(-1);
    QTest::keyClick(shelf,Qt::Key_Return);
    QCOMPARE(activated.count(),3);
    QVERIFY(!shelf->grab().isNull());
}

void NativeTests::setlists() {
    QTemporaryDir dir; QVERIFY(dir.isValid()); const QString path=dir.filePath("setlists.json");
    const QString first=QString(64,'a')+"-first.pdf", second=QString(64,'b')+"-second.pdf";
    QString error; Setlists lists(path); QVERIFY(lists.load(&error)); QVERIFY(lists.create("演奏会",&error));
    QVERIFY(!lists.create("演奏会",&error)); QVERIFY(!lists.add("演奏会","../escape.pdf",&error));
    QVERIFY(lists.add("演奏会",first,&error)); QVERIFY(lists.add("演奏会",second,&error)); QVERIFY(lists.add("演奏会",first,&error));
    QVERIFY(lists.move("演奏会",2,0,&error)); QCOMPARE(lists.entries("演奏会"),QStringList({first,first,second}));
    QVERIFY(lists.remove("演奏会",1,&error)); QCOMPARE(lists.entries("演奏会"),QStringList({first,second}));
    Setlists reloaded(path); QVERIFY(reloaded.load(&error)); QCOMPARE(reloaded.entries("演奏会"),QStringList({first,second}));
    QVERIFY(reloaded.rename("演奏会","練習",&error)); QCOMPARE(reloaded.entries("練習"),QStringList({first,second}));
    QVERIFY(reloaded.removeList("練習",&error)); QVERIFY(reloaded.names().isEmpty());
    QFile corrupt(path); QVERIFY(corrupt.open(QIODevice::WriteOnly|QIODevice::Truncate)); QCOMPARE(corrupt.write("{invalid"),qint64(8)); corrupt.close();
    Setlists broken(path); QVERIFY(!broken.load(&error)); QVERIFY(!broken.create("new",&error));
    QVERIFY(corrupt.open(QIODevice::ReadOnly)); QCOMPARE(corrupt.readAll(),QByteArray("{invalid"));
}

void NativeTests::autoScroll() {
    QTemporaryDir dir; QVERIFY(dir.isValid()); const QString source=dir.filePath("tall.png");
    QImage image(100,400,QImage::Format_RGB32); image.fill(Qt::white); QVERIFY(image.save(source));
    ScoreView view(nullptr,dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(source));
    AutoScrollController scroll(&view); bool stopped=false; scroll.onStopped=[&] { stopped=true; };
    scroll.start(); QVERIFY(!scroll.isActive()); QVERIFY(stopped);
    stopped=false; view.setDisplayMode(ScoreView::DisplayMode::Continuous); QVERIFY(view.verticalScrollBar()->maximum()>50);
    const int start=view.verticalScrollBar()->value(); scroll.start(); QVERIFY(scroll.isActive());
    scroll.advance(500); scroll.advance(500); QCOMPARE(view.verticalScrollBar()->value(),start+40);
    scroll.setSpeed(100); scroll.advance(500); QCOMPARE(view.verticalScrollBar()->value(),start+90);
    view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum()-1); scroll.advance(100);
    QVERIFY(!scroll.isActive()); QVERIFY(stopped);
}

void NativeTests::exportPdf() {
    QTemporaryDir dir; QVERIFY(dir.isValid()); const QString source=dir.filePath("source.pdf");
    { QPdfWriter writer(source); QPainter painter(&writer); painter.drawText(100,100,"first page"); QVERIFY(writer.setPageSize(QPageSize(QPageSize::A5))); QVERIFY(writer.newPage()); painter.drawText(100,100,"second page"); }
    QFile before(source); QVERIFY(before.open(QIODevice::ReadOnly)); const QByteArray original=before.readAll(); before.close();
    ScoreView view(nullptr,dir.path()); view.resize(500,500); view.show(); QVERIFY(view.open(source)); view.setPen(true); view.setPenWidth(0.02);
    const QPoint center=view.pageViewportRect(0).center().toPoint();
    QTest::mousePress(view.viewport(),Qt::LeftButton,Qt::NoModifier,center-QPoint(25,0));
    QTest::mouseRelease(view.viewport(),Qt::LeftButton,Qt::NoModifier,center+QPoint(25,0));
    QString error; QVERIFY(!view.exportPdf(source,&error)); QVERIFY(!error.isEmpty());
    const QString destination=dir.filePath("annotated.pdf"); error.clear(); QVERIFY2(view.exportPdf(destination,&error),qPrintable(error));
    QVERIFY(before.open(QIODevice::ReadOnly)); QCOMPARE(before.readAll(),original); before.close();
    QPdfDocument output; QCOMPARE(output.load(destination),QPdfDocument::Error::None); QCOMPARE(output.pageCount(),2);
    QPdfDocument originalPdf; QCOMPARE(originalPdf.load(source),QPdfDocument::Error::None);
    for (int i=0;i<2;++i) {
        const QSizeF actual=output.pagePointSize(i), expected=originalPdf.pagePointSize(i);
        QVERIFY(qAbs(actual.width()-expected.width())<1.0); QVERIFY(qAbs(actual.height()-expected.height())<1.0);
    }
    const QImage first=output.render(0,QSize(400,400)); const QImage second=output.render(1,QSize(400,400));
    QVERIFY(!first.isNull()); QVERIFY(!second.isNull());
    bool foundRed=false;
    for (int y=190;y<=210;++y) for (int x=170;x<=230;++x) { const QColor c=first.pixelColor(x,y); if (c.red()>180 && c.green()<100 && c.blue()<100) foundRed=true; }
    QVERIFY(foundRed); const QColor blank=second.pixelColor(200,200); QVERIFY(blank.red()>200 && blank.green()>200 && blank.blue()>200);
    const QString imagePath=dir.filePath("source.png"); QImage image(100,200,QImage::Format_RGB32); image.fill(Qt::white); QVERIFY(image.save(imagePath));
    QVERIFY(view.open(imagePath)); const QString imagePdf=dir.filePath("image.pdf"); error.clear(); QVERIFY2(view.exportPdf(imagePdf,&error),qPrintable(error));
    QPdfDocument converted; QCOMPARE(converted.load(imagePdf),QPdfDocument::Error::None); QCOMPARE(converted.pageCount(),1);
}

void NativeTests::shortcutSettings() {
    QTemporaryDir dir; QVERIFY(dir.isValid());
    QSettings settings(dir.filePath("settings.ini"),QSettings::IniFormat);
    auto keys=loadShortcuts(settings); QVERIFY(shortcutConflict(shortcutSpecs(),keys).isEmpty());
    QMap<QString,QList<QKeySequence>> conflict=keys; conflict["next"]={QKeySequence(Qt::Key_Left)};
    QVERIFY(!shortcutConflict(shortcutSpecs(),conflict).isEmpty());
    conflict=keys; conflict["next"]={QKeySequence(Qt::Key_Escape)}; QVERIFY(!shortcutConflict(shortcutSpecs(),conflict).isEmpty());
    QWidget parent; parent.show(); QAction updates(&parent); bool applied=false;
    QTimer::singleShot(0,&parent,[&] {
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget()); QVERIFY(dialog);
        QKeySequenceEdit *next=nullptr;
        for (auto *editor:dialog->findChildren<QKeySequenceEdit*>()) if (editor->accessibleName()==QObject::tr("次のページ")) next=editor;
        QVERIFY(next); next->setKeySequence(QKeySequence(Qt::Key_N));
        auto *buttons=dialog->findChild<QDialogButtonBox*>(); QVERIFY(buttons); buttons->button(QDialogButtonBox::Ok)->click();
    });
    showSettings(&parent,settings,&updates,[&] { applied=true; }); QVERIFY(applied);
    QSettings reloaded(dir.filePath("settings.ini"),QSettings::IniFormat);
    keys=loadShortcuts(reloaded); QCOMPARE(keys.value("next"),QList<QKeySequence>{QKeySequence(Qt::Key_N)});
    const QString pdf=dir.filePath("score.pdf");
    { QPdfWriter writer(pdf); QPainter painter(&writer); painter.drawText(100,100,"1"); QVERIFY(writer.newPage()); painter.drawText(100,100,"2"); }
    ScoreView view(nullptr,dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(pdf)); view.setNavigationKeys(keys); view.setFocus();
    QTest::keyClick(&view,Qt::Key_Right); QCOMPARE(view.currentPage(),1);
    QTest::keyClick(&view,Qt::Key_N); QCOMPARE(view.currentPage(),2);
    QTest::keyClick(&view,Qt::Key_Left); QCOMPARE(view.currentPage(),1);
    bool checked=false; QObject::connect(&updates,&QAction::triggered,&parent,[&] { checked=true; });
    QTimer::singleShot(0,&parent,[&] {
        auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget()); QVERIFY(dialog);
        auto *tabs=dialog->findChild<QTabWidget*>(); QVERIFY(tabs); tabs->setCurrentIndex(1);
        for (auto *button:dialog->findChildren<QPushButton*>()) if (button->text()==QObject::tr("更新を確認")) button->click();
        dialog->reject();
    });
    showSettings(&parent,reloaded,&updates,[] {}); QVERIFY(checked);
}

void NativeTests::smoothInk() {
    const QVector<QPointF> points{{0,0},{0.5,0},{1,1}};
    const QPainterPath path=inkPath(points,QRectF(0,0,100,100));
    QVERIFY(path.elementCount()>3);
    QCOMPARE(path.currentPosition(),QPointF(100,100));
    bool hasCurve=false;
    for (int i=0;i<path.elementCount();++i) if (path.elementAt(i).isCurveTo()) hasCurve=true;
    QVERIFY(hasCurve);
}

void NativeTests::imageInkPersists() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString path = dir.filePath("score.png");
    QImage image(200, 200, QImage::Format_RGB32); image.fill(Qt::white);
    image.setPixel(0, 0, QRandomGenerator::global()->generate());
    QVERIFY(image.save(path));
    QFile f(path); QVERIFY(f.open(QIODevice::ReadOnly));
    QCryptographicHash hash(QCryptographicHash::Sha256); QVERIFY(hash.addData(&f));
    QString saved = dir.path() + "/annotations/" + QString::fromLatin1(hash.result().toHex()) + ".json";
    // Use a unique image so an earlier test run cannot affect this test.
    ScoreView view(nullptr, dir.path()); view.resize(400, 400); view.show();
    QVERIFY(view.open(path)); view.setPen(true);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(100,100));
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(100,100));
    QFile annotations(saved); QVERIFY(annotations.open(QIODevice::ReadOnly));
    QJsonDocument json = QJsonDocument::fromJson(annotations.readAll());
    QVERIFY(json.object().value("0").toArray().size() >= 1);
    annotations.close();
    view.undo();
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray().size(), 0);
    annotations.close(); view.redo();
    ScoreView reloaded(nullptr, dir.path()); reloaded.resize(400,400); QVERIFY(reloaded.open(path));
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray().size(), 1);
}

void NativeTests::importAndTools() {
    QTemporaryDir dir; QVERIFY(dir.isValid()); const QString source=dir.filePath("score.png");
    QImage image(200,200,QImage::Format_RGB32); image.fill(Qt::white); QVERIFY(image.save(source));
    QString error; const QString imported=importScore(source,dir.path(),&error); QVERIFY2(!imported.isEmpty(),qPrintable(error));
    QCOMPARE(importScore(source,dir.path(),&error),imported);
    const QString received=importScore(source,dir.path(),&error,QString::fromUtf8("受信楽譜"));
    QVERIFY2(!received.isEmpty(),qPrintable(error)); QVERIFY(received.endsWith(QString::fromUtf8("受信楽譜.png")));
    ScoreView view(nullptr,dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(imported));
    view.setTool(ScoreView::Tool::Highlighter);
    QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,QPoint(200,200));
    QFile f(source); QVERIFY(f.open(QIODevice::ReadOnly)); QCryptographicHash hash(QCryptographicHash::Sha256); QVERIFY(hash.addData(&f));
    QFile saved(dir.filePath("annotations/"+QString::fromLatin1(hash.result().toHex())+".json"));
    auto read=[&] { saved.open(QIODevice::ReadOnly); auto array=QJsonDocument::fromJson(saved.readAll()).object().value("0").toArray(); saved.close(); return array; };
    QCOMPARE(read().size(),1); QCOMPARE(QColor(read()[0].toObject()["color"].toString()).alpha(),90);
    view.setTool(ScoreView::Tool::Eraser); QTest::mouseClick(view.viewport(),Qt::LeftButton,Qt::NoModifier,QPoint(200,200));
    QCOMPARE(read().size(),0); view.undo(); QCOMPARE(read().size(),1); view.redo(); QCOMPARE(read().size(),0);
}

void NativeTests::touchNavigation() {
    QTemporaryDir dir; const QString path=dir.filePath("pages.pdf");
    { QPdfWriter writer(path); QPainter painter(&writer); painter.drawText(100,100,"1"); QVERIFY(writer.newPage()); painter.drawText(100,100,"2"); }
    ScoreView view(nullptr,dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(path));
    auto *device=QTest::createTouchDevice();
    QTest::touchEvent(view.viewport(),device).press(0,QPoint(390,200),view.viewport());
    QTest::touchEvent(view.viewport(),device).release(0,QPoint(390,200),view.viewport());
    QCOMPARE(view.currentPage(),2);
    QTest::touchEvent(view.viewport(),device).press(0,QPoint(10,200),view.viewport());
    QTest::touchEvent(view.viewport(),device).release(0,QPoint(10,200),view.viewport());
    QCOMPARE(view.currentPage(),1);
}

void NativeTests::spreadNavigation() {
    QTemporaryDir dir; QVERIFY(dir.isValid());
    const QString path=dir.filePath("five-pages.pdf");
    { QPdfWriter writer(path); QPainter painter(&writer); for (int i=0;i<5;++i) { if (i) QVERIFY(writer.newPage()); painter.drawText(100,100,QString::number(i+1)); } }
    ScoreView view(nullptr,dir.path()); view.resize(700,400); view.show(); QVERIFY(view.open(path));
    view.setDisplayMode(ScoreView::DisplayMode::TwoPages);
    QCOMPARE(view.currentPage(),1); QVERIFY(!view.pageViewportRect(1).isEmpty());
    QTest::keyClick(&view,Qt::Key_Right); QCOMPARE(view.currentPage(),3);
    QVERIFY(!view.pageViewportRect(2).isEmpty()); QVERIFY(!view.pageViewportRect(3).isEmpty());
    QTest::keyClick(&view,Qt::Key_Right); QCOMPARE(view.currentPage(),5);
    QVERIFY(!view.pageViewportRect(4).isEmpty());
    QTest::keyClick(&view,Qt::Key_Left); QCOMPARE(view.currentPage(),3);
    view.setDisplayMode(ScoreView::DisplayMode::Continuous);
    view.goToPage(4); QCOMPARE(view.currentPage(),5);
    QVERIFY(view.pageViewportRect(4).intersects(view.viewport()->rect()));
    view.setDisplayMode(ScoreView::DisplayMode::Single); QCOMPARE(view.currentPage(),5);
}

void NativeTests::versions() {
    QVERIFY(isNewerRelease(R"([{"tag_name":"v0.2.0","prerelease":true}])", "0.1.0"));
    QVERIFY(!isNewerRelease(R"([{"tag_name":"v0.1.0"}])", "0.1.0"));
    QVERIFY(!isNewerRelease(R"([{"tag_name":"v0.2.0-rc1"}])", "0.1.0"));
    QVERIFY(!isNewerRelease(R"([{"tag_name":"v0.2.0","draft":true}])", "0.1.0"));
    QVERIFY(!isNewerRelease("invalid json", "0.1.0"));
}

void NativeTests::pageTurnMotion() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path=dir.filePath("turn.pdf");
    {
        QPdfWriter writer(path);
        QPainter painter(&writer);
        for (int i=0;i<3;++i) {
            if (i) QVERIFY(writer.newPage());
            painter.fillRect(0,0,writer.width(),writer.height(),i==2 ? Qt::blue : Qt::red);
        }
    }
    struct MotionStyle : QProxyStyle {
        bool animations=true;
        int styleHint(StyleHint hint,const QStyleOption *option,const QWidget *widget,
                      QStyleHintReturn *result) const override {
            if (hint==SH_Widget_Animation_Duration) return animations ? 115 : 0;
            return QProxyStyle::styleHint(hint,option,widget,result);
        }
    } style;
    ScoreView view(nullptr,dir.path());
    view.setStyle(&style);
    view.resize(400,400);
    view.show();
    QVERIFY(view.open(path));
    view.viewport()->grab();
    const bool motion=view.allowPageMotion(); // Respect the host's accessibility setting.
    view.changePage(1);
    QCOMPARE(view.currentPage(),2);
    QCOMPARE(view.turnPending,motion);
    if (motion) QVERIFY(view.turnOffset>0);
    view.viewport()->grab();
    QVERIFY(!view.turnPending);
    view.changePage(-1);
    QCOMPARE(view.currentPage(),1);
    if (motion) QVERIFY(view.turnOffset<0);
    view.viewport()->grab();
    view.changePage(1);
    view.changePage(1);
    QCOMPARE(view.currentPage(),3);
    const QImage frame=view.viewport()->grab().toImage();
    QVERIFY(frame.pixelColor(frame.rect().center()).blue()>200);
    QTRY_COMPARE(view.turnOffset,0);
    QCOMPARE(view.currentPage(),3);
    view.changePage(1);
    QVERIFY(!view.turnPending);
    style.animations=false;
    view.changePage(-1);
    QCOMPARE(view.currentPage(),2);
    QVERIFY(!view.turnPending);
    QCOMPARE(view.turnOffset,0);
    style.animations=true;
    view.setPageTurnAnimationEnabled(false);
    view.changePage(-1);
    QCOMPARE(view.currentPage(),1);
    QVERIFY(!view.turnPending);
    QCOMPARE(view.turnOffset,0);
    view.setPageTurnAnimationEnabled(true);
    view.setZoom(1.2);
    view.changePage(1);
    QCOMPARE(view.currentPage(),2);
    QVERIFY(!view.turnPending);
    view.setZoom(1.0);
    view.setDisplayMode(ScoreView::DisplayMode::Continuous);
    view.goToPage(0);
    view.changePage(1);
    QCOMPARE(view.currentPage(),2);
    QVERIFY(!view.turnPending);
    QCOMPARE(view.turnOffset,0);
}

void NativeTests::pdfPages() {
    QTemporaryDir dir; QVERIFY(dir.isValid());
    QString path=dir.filePath("score.pdf");
    { QPdfWriter writer(path); QPainter painter(&writer); painter.drawText(100,100,"page 1"); QVERIFY(writer.newPage()); painter.drawText(100,100,"page 2"); }
    ScoreView view(nullptr, dir.path()); view.resize(400,400); view.show(); QVERIFY(view.open(path));
    QCOMPARE(view.pageCount(), 2); QCOMPARE(view.currentPage(), 1);
    view.setPen(true);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    view.changePage(1); QCOMPARE(view.currentPage(), 2);
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    view.changePage(1); QCOMPARE(view.currentPage(), 2);
    view.changePage(-1); QCOMPARE(view.currentPage(), 1);
    QFile pdf(path); QVERIFY(pdf.open(QIODevice::ReadOnly));
    QCryptographicHash hash(QCryptographicHash::Sha256); QVERIFY(hash.addData(&pdf));
    QFile annotations(dir.filePath("annotations/" + QString::fromLatin1(hash.result().toHex()) + ".json"));
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    const auto data = QJsonDocument::fromJson(annotations.readAll()).object();
    annotations.close();
    QCOMPARE(data.value("0").toArray().size(), 1);
    QCOMPARE(data.value("1").toArray().size(), 1);
    view.setFocus();
    for (int key : {Qt::Key_Right,Qt::Key_Down,Qt::Key_PageDown,Qt::Key_Space,Qt::Key_End}) {
        view.goToPage(0); QTest::keyClick(&view, static_cast<Qt::Key>(key)); QCOMPARE(view.currentPage(), 2);
    }
    for (int key : {Qt::Key_Left,Qt::Key_Up,Qt::Key_PageUp,Qt::Key_Home}) {
        view.goToPage(1); QTest::keyClick(&view, static_cast<Qt::Key>(key)); QCOMPARE(view.currentPage(), 1);
    }
    const double initialZoom=view.zoomFactor();
    QTest::keyClick(&view, Qt::Key_Equal); QVERIFY(view.zoomFactor()>initialZoom);
    QTest::keyClick(&view, Qt::Key_Minus); QVERIFY(qAbs(view.zoomFactor()-initialZoom)<0.001);
    QTest::keyClick(&view, Qt::Key_Plus); QVERIFY(view.zoomFactor()>initialZoom);
    view.setZoom(1.0);
    view.setDisplayMode(ScoreView::DisplayMode::TwoPages);
    QVERIFY(!view.pageViewportRect(0).isEmpty());
    QVERIFY(!view.pageViewportRect(1).isEmpty());
    QVERIFY(view.pageViewportRect(0).right() < view.pageViewportRect(1).left());
    const QPoint rightPage = view.pageViewportRect(1).center().toPoint();
    QTest::mousePress(view.viewport(), Qt::LeftButton, Qt::NoModifier, rightPage);
    QTest::mouseRelease(view.viewport(), Qt::LeftButton, Qt::NoModifier, rightPage);
    QTabletEvent press(QEvent::TabletPress, QPointingDevice::primaryPointingDevice(), rightPage, rightPage, 1.0,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::LeftButton);
    QTabletEvent release(QEvent::TabletRelease, QPointingDevice::primaryPointingDevice(), rightPage, rightPage, 0.0,0,0,0,0,0,Qt::NoModifier,Qt::LeftButton,Qt::NoButton);
    QCoreApplication::sendEvent(view.viewport(), &press);
    QCoreApplication::sendEvent(view.viewport(), &release);
    view.setDisplayMode(ScoreView::DisplayMode::Continuous);
    QVERIFY(view.verticalScrollBar()->maximum()>0);
    view.goToPage(1);
    QCOMPARE(view.currentPage(), 2);
    QVERIFY(view.pageViewportRect(1).intersects(view.viewport()->rect()));
    const qreal before = view.pageViewportRect(1).width();
    view.setZoom(1.5);
    QVERIFY(view.pageViewportRect(1).width()>before);
    QFile saved(dir.filePath("annotations/" + QString::fromLatin1(hash.result().toHex()) + ".json"));
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(saved.readAll()).object().value("1").toArray().size(), 3);
}

QTEST_MAIN(NativeTests)
#include "tests.moc"
