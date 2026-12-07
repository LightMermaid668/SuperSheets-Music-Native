#define SUPERSHEETS_TEST
#include "main.cpp"
#include <QPdfWriter>
#include <QRandomGenerator>
#include <QTemporaryDir>
#include <QtTest>

class NativeTests : public QObject {
    Q_OBJECT
private slots:
    void imageInkPersists();
    void pdfPages();
    void spreadNavigation();
    void versions();
};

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
    ScoreView reloaded(nullptr, dir.path()); reloaded.resize(400,400); QVERIFY(reloaded.open(path));
    reloaded.undo();
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray().size(), 0);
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
