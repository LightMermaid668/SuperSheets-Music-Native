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
    QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, QPoint(100,100));
    QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, QPoint(100,100));
    QFile annotations(saved); QVERIFY(annotations.open(QIODevice::ReadOnly));
    QJsonDocument json = QJsonDocument::fromJson(annotations.readAll());
    QVERIFY(json.object().value("0").toArray().size() >= 1);
    annotations.close();
    ScoreView reloaded(nullptr, dir.path()); reloaded.resize(400,400); QVERIFY(reloaded.open(path));
    reloaded.undo();
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(annotations.readAll()).object().value("0").toArray().size(), 0);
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
    QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    view.changePage(1); QCOMPARE(view.currentPage(), 2);
    QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, QPoint(200,200));
    view.changePage(1); QCOMPARE(view.currentPage(), 2);
    view.changePage(-1); QCOMPARE(view.currentPage(), 1);
    QFile pdf(path); QVERIFY(pdf.open(QIODevice::ReadOnly));
    QCryptographicHash hash(QCryptographicHash::Sha256); QVERIFY(hash.addData(&pdf));
    QFile annotations(dir.filePath("annotations/" + QString::fromLatin1(hash.result().toHex()) + ".json"));
    QVERIFY(annotations.open(QIODevice::ReadOnly));
    const auto data = QJsonDocument::fromJson(annotations.readAll()).object();
    QCOMPARE(data.value("0").toArray().size(), 1);
    QCOMPARE(data.value("1").toArray().size(), 1);
}

QTEST_MAIN(NativeTests)
#include "tests.moc"
