#include "../src/qt/qt_window.hpp"
#include "../src/qt/language.hpp"
#include <QMenuBar>
#include <QSettings>
#include <QLabel>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

class DesktopTest : public QObject {
    Q_OBJECT
    QTemporaryDir settingsDirectory;
    QString cli = qEnvironmentVariable("ASTROZIP_TEST_CLI");
    static QByteArray sample(int width = 256, int frames = 1) {
        QByteArray data(178 + width * width * frames, '\0');
        data.replace(0, 14, "LUCAM-RECORDER");
        const quint32 fields[]{0, 0, 0, quint32(width), quint32(width), 8, quint32(frames)};
        for (int i = 0; i < 7; ++i) qToLittleEndian(fields[i], data.data() + 14 + i * 4);
        quint32 rng = 851;
        for (qsizetype i = 178; i < data.size(); ++i) {
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            data[i] = char(rng);
        }
        return data;
    }
    static bool write(const QString &path, const QByteArray &bytes) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    }
    static QByteArray read(const QString &path) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return {};
        return file.readAll();
    }
    // Qt uses '/', while std::filesystem may emit '\\' or mixed separators on Windows.
    // Normalize only the comparison; keep exact Unicode names and the complete absolute path.
    static bool logContainsPath(QString text, const QString &path) {
#ifdef Q_OS_WIN
        text.replace(QChar('\\'), QChar('/'));
#endif
        return text.contains(QDir::fromNativeSeparators(path));
    }
    bool archive(const QString &source) {
        QProcess command;
        command.start(cli, {source, "-c", "--keep", "--threads=2", "--progress=0"});
        return command.waitForFinished(30000) && command.exitCode() == 0;
    }
    static void prepare(AstroZipWindow &window) {
        window.findChild<QCheckBox *>("deleteSource")->setChecked(false);
        window.findChild<QCheckBox *>("closeOnSuccess")->setChecked(false);
        window.findChild<QSpinBox *>("threads")->setValue(2);
        window.findChild<QSpinBox *>("fileJobs")->setValue(1);
        window.show();
    }
    static void answer(int reply) {
        for (auto *widget : QApplication::topLevelWidgets())
            if (auto *box = qobject_cast<QMessageBox *>(widget); box && box->isVisible())
                box->done(reply);
    }
  private slots:
    void initTestCase() {
        QVERIFY(QFileInfo(cli).isExecutable());
        QVERIFY(settingsDirectory.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDirectory.path());
        UiLanguage::instance().select("en");
    }
    void languageSwitching() {
        auto &language = UiLanguage::instance();
        QCOMPARE(UiLanguage::resolveSystemLanguage({"zh-Hans-CN", "en-US"}), QString("zh_CN"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"en-CA", "zh-CN"}), QString("en"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"fr-CA"}), QString("fr"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"zh-Hant-TW"}), QString("zh_TW"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"pt-PT"}), QString("pt_BR"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"ja-JP"}), QString("ja"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"hi-IN"}), QString("en"));
        QCOMPARE(UiLanguage::resolveSystemLanguage({"hi-IN", "de-DE"}), QString("de"));
        QTemporaryDir temp;
        const auto source = temp.path() + QString::fromUtf8("/中文 file.ser");
        const auto original = sample();
        QVERIFY(write(source, original));
        AstroZipWindow window(cli);
        prepare(window);
        QVERIFY(window.findChildren<QMenuBar *>().isEmpty());
        auto *about = window.findChild<QPushButton *>("about");
        QVERIFY(about);
        QCOMPARE(about->text(), QString("About"));
        QVERIFY(window.findChild<QPushButton *>("start")->width() < window.width() / 3);
        QVERIFY(window.findChild<QPushButton *>("cancel")->width() < window.width() / 3);
        window.selectPath(source, 3);
        auto *operation = window.findChild<QComboBox *>("operation");
        auto *timing = window.findChild<QComboBox *>("deletionTiming");
        timing->setCurrentIndex(1);
        auto *selector = window.findChild<QComboBox *>("language");
        QCOMPARE(selector->count(), 14);
        const QStringList expectedOrder{"de", "en", "es", "fr", "it", "nl", "pl",
                                        "pt_BR", "ru", "zh_CN", "zh_TW", "ja", "ko"};
        for (int i = 0; i < expectedOrder.size(); ++i)
            QCOMPARE(selector->itemData(i + 1).toString(), expectedOrder[i]);
        QCOMPARE(selector->itemText(selector->findData("de")), QString("Deutsch"));
        QCOMPARE(selector->itemText(selector->findData("pt_BR")), QString::fromUtf8("Português"));
        for (const auto &code : UiLanguage::supportedLanguages()) {
            const int index = selector->findData(code);
            QVERIFY(index > 0);
            selector->setCurrentIndex(index);
            QCOMPARE(language.effectiveLanguage(), code);
            QVERIFY(!window.findChild<QPushButton *>("start")->text().isEmpty());
            QCOMPARE(operation->currentIndex(), 3);
            QCOMPARE(timing->currentIndex(), 1);
            QCOMPARE(window.findChild<QLineEdit *>("sourcePath")->text(), source);
            QVERIFY(!window.findChild<QCheckBox *>("deleteSource")->isChecked());
            QCOMPARE(QSettings().value("ui/language").toString(), code);
        }
        window.findChild<QComboBox *>("language")->setCurrentIndex(
            window.findChild<QComboBox *>("language")->findData("zh_CN"));
        QCOMPARE(language.effectiveLanguage(), QString("zh_CN"));
        QCOMPARE(about->text(), QString::fromUtf8("关于"));
        QCOMPARE(window.findChild<QPushButton *>("start")->text(), QString::fromUtf8("开始"));
        QCOMPARE(operation->currentIndex(), 3);
        QCOMPARE(operation->currentText(), QString::fromUtf8("校验并删除原文件"));
        QCOMPARE(timing->currentIndex(), 1);
        QCOMPARE(timing->currentText(), QString::fromUtf8("每个文件成功后"));
        QCOMPARE(window.findChild<QLineEdit *>("sourcePath")->text(), source);
        QVERIFY(!window.findChild<QCheckBox *>("deleteSource")->isChecked());
        QCOMPARE(QSettings().value("ui/language").toString(), QString("zh_CN"));
        QCOMPARE(QCoreApplication::translate("QPlatformTheme", "&Yes"), QString::fromUtf8("是(&Y)"));
        QVERIFY(!language.select("invalid"));
        QCOMPARE(language.effectiveLanguage(), QString("zh_CN"));
        // A real conversion in Chinese still uses the same CLI arguments and bytes.
        operation->setCurrentIndex(0);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QVERIFY(!window.findChild<QComboBox *>("language")->isEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QCOMPARE(done[0][0].toInt(), 0);
        QCOMPARE(read(source), original);
        QVERIFY(QFile::exists(source + ".az"));
        QVERIFY(window.findChild<QLabel *>("status")->text().contains(QString::fromUtf8("已成功完成")));
        window.findChild<QComboBox *>("language")->setCurrentIndex(
            window.findChild<QComboBox *>("language")->findData("en"));
        QCOMPARE(window.findChild<QPushButton *>("start")->text(), QString("Start"));
        QVERIFY(window.findChild<QLabel *>("status")->text().contains("Completed successfully"));
        QCOMPARE(operation->currentIndex(), 0);
        QVERIFY(window.findChild<QComboBox *>("language")->isEnabled());
        window.findChild<QComboBox *>("language")->setCurrentIndex(
            window.findChild<QComboBox *>("language")->findData("system"));
        QCOMPARE(language.selection(), QString("system"));
        language.select("en");
    }
    void browseFileAndFolder() {
        QTemporaryDir temp;
        const auto source = temp.path() + "/sample.ser";
        QVERIFY(write(source, sample()));
        AstroZipWindow window(cli);
        prepare(window);
        for (const auto &path : {source, temp.path()}) {
            QTimer::singleShot(20, &window, [path] {
                for (auto *widget : QApplication::topLevelWidgets()) {
                    if (auto *dialog = qobject_cast<QFileDialog *>(widget)) {
                        dialog->selectFile(path);
                        auto *filename = dialog->findChild<QLineEdit *>("fileNameEdit");
                        if (filename) filename->setText(path);
                        QMetaObject::invokeMethod(dialog, "accept", Qt::QueuedConnection);
                    }
                }
            });
            window.findChild<QPushButton *>("browse")->click();
            QCOMPARE(window.findChild<QLineEdit *>("sourcePath")->text(), path);
            QVERIFY(!window.isRunning());
        }
        const auto imagePath = qEnvironmentVariable("ASTROZIP_TEST_SCREENSHOT");
        if (!imagePath.isEmpty()) QVERIFY(window.grab().save(imagePath));
    }
    void roundTripUnicode() {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const auto root = temp.path() + QString::fromUtf8("/中文 capture & spaces");
        QVERIFY(QDir().mkpath(root));
        const auto source = root + "/sample.ser";
        const auto original = sample();
        QVERIFY(write(source, original));
        AstroZipWindow window(cli);
        prepare(window);
        window.selectPath(source);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QCOMPARE(done[0][0].toInt(), 0);
        QVERIFY(QFile::exists(source + ".az"));
        QCOMPARE(read(source), original);
        QVERIFY(QFile::remove(source));
        window.selectPath(source + ".az");
        QCOMPARE(window.findChild<QComboBox *>("operation")->currentIndex(), 1);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 2, 30000);
        QCOMPARE(done[1][0].toInt(), 0);
        QCOMPARE(read(source), original);
        QVERIFY(QFile::exists(source + ".az"));
        QVERIFY(window.isVisible());
    }
    void explorerAutoStart() {
        const auto gui = qEnvironmentVariable("ASTROZIP_TEST_GUI");
        QVERIFY(QFileInfo(gui).isExecutable());
#ifdef Q_OS_MACOS
        const QFileInfo bundledEngine(QDir(QFileInfo(gui).absolutePath()).filePath("astrozip-cli"));
        QVERIFY(bundledEngine.isExecutable());
        QVERIFY2(bundledEngine.canonicalFilePath() != QFileInfo(gui).canonicalFilePath(),
                 "The bundled GUI and CLI must be different files");
#endif
        QTemporaryDir temp;
        const auto source = temp.path() + QString::fromUtf8("/自动 capture & spaces.ser");
        const auto original = sample();
        QVERIFY(write(source, original));
        QProcess application;
        application.setProcessChannelMode(QProcess::MergedChannels);
        // Verify the executable is the GUI with its adjacent engine, not an overwritten CLI.
        application.start(gui, {"--self-test"});
        QVERIFY(application.waitForStarted(10000));
        QVERIFY(application.waitForFinished(30000));
        const auto selfTestOutput = QString::fromUtf8(application.readAllStandardOutput());
        QVERIFY2(application.exitStatus() == QProcess::NormalExit && application.exitCode() == 0,
                 qPrintable(QString("GUI self-test exit %1:\n%2").arg(application.exitCode()).arg(selfTestOutput)));
        application.start(gui, {"--start", "--compress", source});
        QVERIFY(application.waitForStarted(10000));
        QVERIFY2(application.waitForFinished(30000), "Automatic conversion did not finish and close");
        const auto compressionOutput = QString::fromUtf8(application.readAllStandardOutput());
        QVERIFY2(application.exitStatus() == QProcess::NormalExit && application.exitCode() == 0,
                 qPrintable(QString("GUI compression exit %1:\n%2").arg(application.exitCode()).arg(compressionOutput)));
        QVERIFY(!QFile::exists(source));
        QVERIFY(QFile::exists(source + ".az"));
        application.start(gui, {"--start", "--decompress", source + ".az"});
        QVERIFY(application.waitForStarted(10000));
        QVERIFY(application.waitForFinished(30000));
        const auto decompressionOutput = QString::fromUtf8(application.readAllStandardOutput());
        QVERIFY2(application.exitStatus() == QProcess::NormalExit && application.exitCode() == 0,
                 qPrintable(QString("GUI decompression exit %1:\n%2").arg(application.exitCode()).arg(decompressionOutput)));
        QCOMPARE(read(source), original);
        QVERIFY(!QFile::exists(source + ".az"));
    }
    void verifiedCleanup_data() {
        QTest::addColumn<int>("operation");
        QTest::addColumn<bool>("close");
        QTest::newRow("archives-stay-open") << 2 << false;
        QTest::newRow("archives-auto-close") << 2 << true;
        QTest::newRow("originals-stay-open") << 3 << false;
        QTest::newRow("originals-auto-close") << 3 << true;
    }
    void verifiedCleanup() {
        QFETCH(int, operation);
        QFETCH(bool, close);
        QTemporaryDir temp;
        const auto source = temp.path() + "/pair.ser";
        const auto original = sample();
        QVERIFY(write(source, original));
        QVERIFY(archive(source));
        const auto packed = read(source + ".az");
        AstroZipWindow window(cli);
        prepare(window);
        window.selectPath(source, operation);
        QVERIFY(!window.isRunning());
        QVERIFY(!window.findChild<QComboBox *>("verification")->isEnabled());
        QCOMPARE(window.findChild<QComboBox *>("verification")->currentIndex(), 2);
        window.findChild<QCheckBox *>("closeOnSuccess")->setChecked(close);
        QTimer replies;
        connect(&replies, &QTimer::timeout, this, [] { answer(QMessageBox::Yes); });
        replies.start(10);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QCOMPARE(done[0][0].toInt(), 0);
        QCOMPARE(QFile::exists(source), operation == 2);
        QCOMPARE(QFile::exists(source + ".az"), operation == 3);
        QCOMPARE(read(operation == 2 ? source : source + ".az"), operation == 2 ? original : packed);
        QVERIFY(read(window.cleanupLogPath()).contains("CLEANUP_RETAINED: 0"));
        if (close) QTRY_VERIFY(!window.isVisible());
        else QVERIFY(window.isVisible());
        QFile::remove(window.cleanupLogPath());
    }
    void previewRetainedAndMismatch() {
        QTemporaryDir temp;
        const auto source = temp.path() + "/pair.ser";
        auto original = sample();
        QVERIFY(write(source, original));
        QVERIFY(archive(source));
        const auto packed = read(source + ".az");
        const auto orphan = temp.path() + QString::fromUtf8("/未配对.ser");
        QVERIFY(write(orphan, original));
        AstroZipWindow window(cli);
        prepare(window);
        window.findChild<QCheckBox *>("closeOnSuccess")->setChecked(true);
        window.findChild<QCheckBox *>("preview")->setChecked(true);
        window.selectPath(temp.path(), 2);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QCOMPARE(done[0][0].toInt(), 0);
        QCOMPARE(read(source), original);
        QCOMPARE(read(source + ".az"), packed);
        const auto previewLog = window.cleanupLogPath();
        QVERIFY(read(previewLog).contains("DRY RUN: no changes"));
        const auto previewText = QString::fromUtf8(read(previewLog));
        QVERIFY2(logContainsPath(previewText, orphan),
                 qPrintable("Expected retained path: " + orphan + "\nActual log:\n" + previewText));
        QVERIFY(window.isVisible());
        window.findChild<QCheckBox *>("preview")->setChecked(false);
        QTimer replies;
        connect(&replies, &QTimer::timeout, this, [] { answer(QMessageBox::Yes); });
        replies.start(10);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 2, 30000);
        QCOMPARE(done[1][0].toInt(), 0);
        QVERIFY(!QFile::exists(source + ".az"));
        QCOMPARE(read(source), original);
        QCOMPARE(read(orphan), original);
        QVERIFY(window.isVisible());
        const auto visibleLog = window.findChild<QPlainTextEdit *>("log")->toPlainText();
        QVERIFY2(logContainsPath(visibleLog, orphan),
                 qPrintable("Expected retained path: " + orphan + "\nVisible log:\n" + visibleLog));
        const auto retainedLog = window.cleanupLogPath();
        QVERIFY(archive(source));
        original[4096] = char(original[4096] ^ 1);
        QVERIFY(write(source, original));
        window.selectPath(source, 3);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 3, 30000);
        QVERIFY(done[2][0].toInt() != 0);
        QCOMPARE(read(source), original);
        QVERIFY(QFile::exists(source + ".az"));
        QVERIFY(window.isVisible());
        QFile::remove(previewLog);
        QFile::remove(retainedLog);
        QFile::remove(window.cleanupLogPath());
    }
    void declinedCleanup() {
        QTemporaryDir temp;
        const auto source = temp.path() + "/pair.ser";
        QVERIFY(write(source, sample()));
        QVERIFY(archive(source));
        AstroZipWindow window(cli);
        prepare(window);
        window.selectPath(source, 2);
        QTimer replies;
        connect(&replies, &QTimer::timeout, this, [] { answer(QMessageBox::No); });
        replies.start(10);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QVERIFY(done[0][0].toInt() != 0);
        QVERIFY(QFile::exists(source) && QFile::exists(source + ".az"));
        QVERIFY(read(window.cleanupLogPath()).contains("RETAINED "));
        QFile::remove(window.cleanupLogPath());
    }
    void cooperativeCancellation() {
        QTemporaryDir temp;
        const auto source = temp.path() + "/cancel.ser";
        const auto original = sample(1024, 32);
        QVERIFY(write(source, original));
        AstroZipWindow window(cli);
        prepare(window);
        window.findChild<QSpinBox *>("threads")->setValue(1);
        window.selectPath(source);
        QSignalSpy done(&window, &AstroZipWindow::jobFinished);
        window.findChild<QPushButton *>("start")->click();
        QTRY_VERIFY_WITH_TIMEOUT(!QDir(temp.path()).entryList({".astrozip-*.tmp"}, QDir::Files | QDir::Hidden).isEmpty(), 10000);
        window.findChild<QPushButton *>("cancel")->click();
        QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 30000);
        QCOMPARE(done[0][0].toInt(), 2);
        QCOMPARE(read(source), original);
        QVERIFY(QDir(temp.path()).entryList({".astrozip-*.tmp"}, QDir::Files | QDir::Hidden).isEmpty());
        QVERIFY(!QFile::exists(source + ".az"));
        QVERIFY(window.isVisible());
    }
};

QTEST_MAIN(DesktopTest)
#include "qt_smoke.moc"
