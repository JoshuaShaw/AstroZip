#include "qt_window.hpp"
#include "language.hpp"
#include <QSignalBlocker>
#include <QCheckBox>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSpinBox>
#include <QShortcut>
#include <QTemporaryFile>
#include <QTextCursor>
#include <QUrl>
#include <QVBoxLayout>
#include <QUuid>
#include <string_view>
#ifdef Q_OS_WIN
#include "../gui/gui_command_line.hpp"
#include "windows_menu_status.hpp"
#include <shellapi.h>
#endif

namespace {
void addLocalizedItems(QComboBox *combo, std::initializer_list<const char *> keys) {
    for (const auto *key : keys) combo->addItem(uiText(key), QString::fromLatin1(key));
}
// One chooser accepts either a file or the currently selected directory.
class SourceDialog : public QFileDialog {
  public:
    QString selectedPath;
    explicit SourceDialog(QWidget *parent, const QString &directory)
        : QFileDialog(parent, uiText("choose"), directory) {
        setOption(QFileDialog::DontUseNativeDialog);
        setFileMode(QFileDialog::AnyFile);
        setLabelText(QFileDialog::Accept, uiText("select"));
        setNameFilter(uiText("all_files"));
    }
    void showEvent(QShowEvent *event) override {
        QFileDialog::showEvent(event);
        // This is a shortcut list, not a directory tree. Let the file list fill its space.
        if (auto *sidebar = findChild<QWidget *>("sidebar"))
            sidebar->hide();
    }
    void accept() override {
        const auto paths = selectedFiles();
        if (paths.size() == 1 && QFileInfo::exists(paths.front())) {
            selectedPath = paths.front();
            QDialog::accept();
        }
    }
};
}

AstroZipWindow::AstroZipWindow(QString executable, QWidget *parent)
    : QMainWindow(parent), cli(std::move(executable)) {
    setWindowTitle("AstroZip 1.4.0-dev");
    setWindowIcon(QIcon(":/astrozip.png"));
    setAcceptDrops(true);
    auto *body = new QWidget(this);
    auto *layout = new QVBoxLayout(body);
    auto *sourceRow = new QHBoxLayout;
    pathEdit = new QLineEdit;
    pathEdit->setObjectName("sourcePath");
    pathEdit->setPlaceholderText(uiText("path_hint"));
    pathEdit->setMinimumWidth(120);
    pathEdit->setAcceptDrops(false);
    browseButton = localized(new QPushButton, "browse");
    browseButton->setObjectName("browse");
    sourceRow->addWidget(pathEdit, 1);
    sourceRow->addWidget(browseButton);
    layout->addLayout(sourceRow);
    auto *options = new QGridLayout;
    operationCombo = new QComboBox;
    operationCombo->setObjectName("operation");
    addLocalizedItems(operationCombo, {"compress", "decompress", "clean_archives", "clean_originals"});
    checkCombo = new QComboBox;
    checkCombo->setObjectName("verification");
    addLocalizedItems(checkCombo, {"quick", "normal", "full"});
    options->addWidget(localized(new QLabel, "operation"), 0, 0);
    options->addWidget(localized(new QLabel, "checks"), 0, 1);
    options->addWidget(operationCombo, 1, 0);
    options->addWidget(checkCombo, 1, 1);
    deleteCheck = localized(new QCheckBox, "delete_source");
    deleteCheck->setObjectName("deleteSource");
    deleteCheck->setChecked(true);
    deleteCombo = new QComboBox;
    deleteCombo->setObjectName("deletionTiming");
    addLocalizedItems(deleteCombo, {"after_batch", "after_file"});
    options->addWidget(deleteCheck, 2, 0);
    options->addWidget(deleteCombo, 2, 1);
    options->setColumnStretch(0, 1);
    options->setColumnStretch(1, 1);
    layout->addLayout(options);
    auto *limits = new QHBoxLayout;
    threads = new QSpinBox;
    threads->setObjectName("threads");
    threads->setRange(0, 1024);
    jobs = new QSpinBox;
    jobs->setObjectName("fileJobs");
    jobs->setRange(0, 64);
    profileCheck = localized(new QCheckBox, "profile");
    profileCheck->setObjectName("profile");
    limits->addWidget(localized(new QLabel, "threads"));
    limits->addWidget(threads);
    limits->addWidget(localized(new QLabel, "file_jobs"));
    limits->addWidget(jobs);
    limits->addWidget(profileCheck);
    limits->addWidget(localized(new QLabel, "auto"));
    layout->addLayout(limits);
    auto *tools = new QHBoxLayout;
    previewCheck = localized(new QCheckBox, "preview");
    previewCheck->setObjectName("preview");
    saveButton = localized(new QPushButton, "save_log_button");
    saveButton->setObjectName("saveLog");
    tools->addWidget(previewCheck);
    tools->addStretch();
    tools->addWidget(saveButton);
#ifdef Q_OS_WIN
    installButton = localized(new QPushButton, "install_menu");
    installButton->setObjectName("installMenu");
    removeButton = localized(new QPushButton, "remove_menu");
    removeButton->setObjectName("removeMenu");
    tools->addWidget(installButton);
    tools->addWidget(removeButton);
    connect(installButton, &QPushButton::clicked, this, [this] { changeShellMenu(true); });
    connect(removeButton, &QPushButton::clicked, this, [this] { changeShellMenu(false); });
#endif
    layout->addLayout(tools);
    status = new QLabel;
    status->setObjectName("status");
    status->setWordWrap(true);
    layout->addWidget(status);
    auto *progressRow = new QHBoxLayout;
    progress = new QProgressBar;
    progress->setObjectName("progress");
    progress->setRange(0, 1000);
    progress->setTextVisible(false);
    percentage = new QLabel("0.0%");
    percentage->setMinimumWidth(50);
    percentage->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    percentage->setObjectName("percentage");
    progressRow->addWidget(progress, 1);
    progressRow->addWidget(percentage);
    layout->addLayout(progressRow);
    log = new QPlainTextEdit;
    log->setObjectName("log");
    log->setReadOnly(true);
    log->setLineWrapMode(QPlainTextEdit::NoWrap);
    log->setMaximumBlockCount(5000);
    log->setMinimumHeight(90);
    layout->addWidget(log, 1);
    autoCloseCheck = localized(new QCheckBox, "close_success");
    autoCloseCheck->setObjectName("closeOnSuccess");
    autoCloseCheck->setToolTip(uiText("close_hint"));
    autoCloseCheck->setChecked(true);
    layout->addWidget(autoCloseCheck);
    auto *actions = new QHBoxLayout;
    startButton = localized(new QPushButton, "start");
    startButton->setObjectName("start");
    startButton->setDefault(true);
    cancelButton = localized(new QPushButton, "cancel");
    cancelButton->setObjectName("cancel");
    startButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    cancelButton->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    startButton->setMinimumWidth(80);
    cancelButton->setMinimumWidth(80);
    actions->addWidget(startButton);
    actions->addWidget(cancelButton);
    actions->addStretch();
    actions->addWidget(localized(new QLabel, "language"));
    languageCombo = new QComboBox;
    languageCombo->setObjectName("language");
    languageCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    languageCombo->setAccessibleName(uiText("language"));
    actions->addWidget(languageCombo);
    auto *aboutButton = localized(new QPushButton, "about_button");
    aboutButton->setObjectName("about");
    actions->addWidget(aboutButton);
    connect(aboutButton, &QPushButton::clicked, this, [this] {
        QMessageBox::about(this, "AstroZip", uiText("about_text"));
    });
    layout->addLayout(actions);
    setCentralWidget(body);
    resize(560, 380);
    // Keep the platform quit shortcut and the existing safe close/cancel path.
    auto *quit = new QShortcut(QKeySequence::Quit, this);
    connect(quit, &QShortcut::activated, this, &QWidget::close);
    connect(browseButton, &QPushButton::clicked, this, &AstroZipWindow::browse);
    connect(startButton, &QPushButton::clicked, this, [this] { startJob(); });
    connect(cancelButton, &QPushButton::clicked, this, &AstroZipWindow::cancel);
    connect(saveButton, &QPushButton::clicked, this, &AstroZipWindow::saveLog);
    connect(operationCombo, &QComboBox::currentIndexChanged, this, &AstroZipWindow::updateControls);
    connect(deleteCheck, &QCheckBox::toggled, this, &AstroZipWindow::updateControls);
    connect(pathEdit, &QLineEdit::textEdited, this, [this] {
        if (!running) { status->clear(); status->hide(); }
    });
    process.setProcessChannelMode(QProcess::MergedChannels);
#ifdef Q_OS_WIN
    process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *arguments) {
        arguments->flags |= CREATE_NO_WINDOW;
    });
#endif
    connect(&process, &QProcess::readyReadStandardOutput, this, &AstroZipWindow::receive);
    connect(&process, &QProcess::started, this, [this] { if (cancelling) cancel(); });
    connect(&process, &QProcess::finished, this, &AstroZipWindow::finish);
    connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            append(uiText("error_line").arg(process.errorString()));
            finish(7, QProcess::CrashExit);
        }
    });
    ticker.setInterval(250);
    connect(&ticker, &QTimer::timeout, this, &AstroZipWindow::updateStatus);
    setupLanguageSelector();
    updateControls();
#ifdef Q_OS_WIN
    refreshMenuState();
    // Recheck external installs/removals while idle. Never disturb conversion status text.
    menuTicker.setInterval(3000);
    connect(&menuTicker, &QTimer::timeout, this, [this] {
        if (!running && isVisible()) refreshMenuState();
    });
    menuTicker.start();
#endif
}

void AstroZipWindow::selectPath(const QString &path, int operation) {
    if (running) return;
    pathEdit->setText(QFileInfo(path).absoluteFilePath());
    operationCombo->setCurrentIndex(operation >= 0 ? operation :
        (path.endsWith(".az", Qt::CaseInsensitive) ? 1 : 0));
    status->clear();
    status->hide();
}

void AstroZipWindow::updateControls() {
    const bool cleaning = operationCombo->currentIndex() >= 2;
    for (auto *control : {static_cast<QWidget *>(pathEdit), static_cast<QWidget *>(browseButton),
         static_cast<QWidget *>(operationCombo), static_cast<QWidget *>(threads),
         static_cast<QWidget *>(profileCheck), static_cast<QWidget *>(previewCheck),
         static_cast<QWidget *>(autoCloseCheck), static_cast<QWidget *>(saveButton)})
        control->setEnabled(!running);
    checkCombo->setEnabled(!running && !cleaning);
    if (cleaning) checkCombo->setCurrentIndex(2);
    deleteCheck->setEnabled(!running && !cleaning);
    deleteCombo->setEnabled(!running && !cleaning && deleteCheck->isChecked());
    jobs->setEnabled(!running && !cleaning);
    startButton->setEnabled(!running);
    cancelButton->setEnabled(running && !cancelling);
    updateMenuButtons();
    if (languageCombo) languageCombo->setEnabled(!running);
    if (!running) {
        status->clear();
        status->hide();
    } else status->show();
}

void AstroZipWindow::browse() {
    QString initial = QFileInfo(pathEdit->text()).absolutePath();
    if (pathEdit->text().isEmpty()) initial = QDir::homePath();
    SourceDialog dialog(this, initial);
    if (dialog.exec() == QDialog::Accepted && !dialog.selectedPath.isEmpty())
        selectPath(dialog.selectedPath, operationCombo->currentIndex());
}

void AstroZipWindow::startJob(bool automatic) {
    if (running) return;
    const QFileInfo source(pathEdit->text());
    if (pathEdit->text().isEmpty() || !source.exists()) {
        QMessageBox::warning(this, "AstroZip", uiText("choose_first"));
        return;
    }
    if (!QFileInfo(cli).isExecutable()) {
        QMessageBox::warning(this, "AstroZip", uiText("missing_cli"));
        return;
    }
    const int op = operationCombo->currentIndex();
    cleanup = op >= 2;
    if (automatic && cleanup) return; // Explorer cleanup actions must always wait for Start.
    preview = previewCheck->isChecked();
    if (!automatic && !cleanup && !preview && deleteCheck->isChecked() &&
        QMessageBox::question(this, uiText("delete_title"),
            op == 1 ? uiText("delete_archives_question")
                    : uiText("delete_originals_question"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    reportPath.clear();
    if (cleanup) {
        QTemporaryFile temporary(QDir::tempPath() + "/AstroZip-cleanup-XXXXXX.log");
        if (!temporary.open()) {
            QMessageBox::warning(this, "AstroZip", uiText("create_log_error"));
            return;
        }
        temporary.setAutoRemove(false);
        reportPath = temporary.fileName();
        temporary.close();
        report.setFileName(reportPath);
        if (!report.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QFile::remove(reportPath);
            reportPath.clear();
            QMessageBox::warning(this, "AstroZip", uiText("open_log_error"));
            return;
        }
    }
    const QStringList operations{"-c", "-d", "--clean=compressed", "--clean=original"};
    const QStringList checks{"--check=quick", "--check=normal", "--check=full"};
    QStringList arguments{source.absoluteFilePath(), operations[op]};
    if (!cleanup)
        arguments << (deleteCheck->isChecked() ? (deleteCombo->currentIndex() == 0
            ? "--delete=deferred" : "--delete=immediate") : "--keep");
    arguments << (cleanup ? QString("--check=full") : checks[checkCombo->currentIndex()]);
    if (threads->value()) arguments << "--threads=" + QString::number(threads->value());
    if (!cleanup && jobs->value()) arguments << "--file-jobs=" + QString::number(jobs->value());
    if (preview) arguments << "--dry-run";
    if (profileCheck->isChecked()) arguments << "--profile";
    arguments << "--progress=1";
    try {
#ifdef Q_OS_WIN
        cancellation.prepare(("Local\\AstroZip.GUI." + QUuid::createUuid().toString()).toStdWString());
#else
        cancellation.prepare();
#endif
    } catch (const std::exception &error) {
        report.close();
        QMessageBox::warning(this, "AstroZip", QString::fromUtf8(error.what()));
        return;
    }
    const auto cancelArgument = cancellation.argument();
    if (!cancelArgument.empty()) arguments << QString::fromStdWString(cancelArgument);
    log->clear();
    decoder = QStringDecoder(QStringDecoder::Utf8);
    pending.clear();
    summary = {};
    completed = total = 0;
    cancelling = closeWhenDone = reportFailed = false;
    closeOnSuccess = autoCloseCheck->isChecked() && !preview;
    running = true;
    updateControls();
    status->setText(uiText("scanning"));
    progress->setRange(0, 0);
    percentage->setText("...");
    if (cleanup) append(uiText("complete_log").arg(reportPath));
    elapsed.start();
    ticker.start();
    process.setWorkingDirectory(QFileInfo(cli).absolutePath());
    // An argument list and an absolute program path avoid a shell and preserve Unicode paths.
    process.start(cli, arguments);
}

void AstroZipWindow::append(const QString &text) {
    auto cursor = log->textCursor();
    cursor.movePosition(QTextCursor::End);
    cursor.insertText(text);
    constexpr int LIMIT = 1024 * 1024;
    if (log->document()->characterCount() > LIMIT) {
        QTextCursor trim(log->document());
        trim.setPosition(0);
        trim.setPosition(log->document()->characterCount() - LIMIT / 2, QTextCursor::KeepAnchor);
        trim.removeSelectedText();
    }
    log->setTextCursor(cursor);
    log->ensureCursorVisible();
}

void AstroZipWindow::observe(const QByteArray &line) {
    if (cleanup) summary.observe(std::string_view(line.constData(), size_t(line.size())));
    static const QRegularExpression tasks("^Tasks: (\\d+)");
    static const QRegularExpression counts("^(\\d+)/(\\d+) ");
    const auto text = QString::fromUtf8(line);
    auto match = tasks.match(text);
    if (match.hasMatch()) total = match.captured(1).toULongLong();
    else {
        match = counts.match(text);
        if (match.hasMatch()) {
            const auto done = match.captured(1).toULongLong();
            const auto count = match.captured(2).toULongLong();
            if (count && done <= count) {
                completed = qMax(completed, done);
                total = count;
            }
        }
    }
    if (total) {
        const int value = int(qMin(1000.0, 1000.0 * double(completed) / double(total)));
        progress->setRange(0, 1000);
        progress->setValue(value);
        percentage->setText(QString::number(value / 10.0, 'f', 1) + "%");
    }
}

void AstroZipWindow::receive() {
    const auto bytes = process.readAllStandardOutput();
    if (bytes.isEmpty()) return;
    if (report.isOpen() && (report.write(bytes) != bytes.size() || !report.flush())) {
        reportFailed = true;
        report.close();
        append(uiText("write_log_error"));
        cancel();
    }
    append(decoder(bytes));
    pending += bytes;
    qsizetype newline = 0;
    while ((newline = pending.indexOf('\n')) >= 0) {
        observe(pending.first(newline));
        pending.remove(0, newline + 1);
    }
    if (pending.endsWith(" [y/N] ")) {
        const auto question = QString::fromUtf8(pending);
        pending.clear();
        ask(question);
    }
    if (pending.size() > 65536) pending = pending.last(32768);
}

void AstroZipWindow::ask(const QString &question) {
    if (cancelling) { process.write("n\n"); return; }
    prompt = new QMessageBox(QMessageBox::Question, uiText("confirm_title"), uiText("engine_question").arg(question),
                            QMessageBox::Yes | QMessageBox::No, this);
    prompt->setDefaultButton(QMessageBox::No);
    prompt->setWindowModality(Qt::WindowModal);
    prompt->setAttribute(Qt::WA_DeleteOnClose);
    connect(prompt, &QMessageBox::finished, this, [this](int answer) {
        prompt = nullptr;
        if (process.state() != QProcess::NotRunning) {
            const bool yes = answer == QMessageBox::Yes && !cancelling;
            process.write(yes ? "y\n" : "n\n");
            append(yes ? uiText("answer_yes") : uiText("answer_no"));
        }
    });
    prompt->open();
}

void AstroZipWindow::cancel() {
    if (!running) return;
    cancelling = true;
    if (prompt) prompt->done(QMessageBox::No);
    // Use the engine's existing event on Windows and SIGINT on POSIX, never forced termination.
    if (!cancellation.request(process.processId()) && process.state() == QProcess::Running)
        append(uiText("cancel_error"));
    cancelButton->setEnabled(false);
    updateStatus();
}

void AstroZipWindow::updateStatus() {
    if (!running) return;
    status->setText((cancelling ? uiText("cancelling") : uiText("working")) +
        (total ? uiText("file_count").arg(completed).arg(total) : QString()) +
        uiText("elapsed").arg(elapsed.elapsed() / 1000));
}

void AstroZipWindow::finish(int code, QProcess::ExitStatus exitStatus) {
    if (!running) return;
    receive();
    if (!pending.isEmpty()) { observe(pending); pending.clear(); }
    if (prompt) prompt->done(QMessageBox::No);
    if (report.isOpen()) {
        if (!report.flush()) reportFailed = true;
        report.close();
    }
    ticker.stop();
    cancellation.reset();
    const bool success = exitStatus == QProcess::NormalExit && code == 0 && !cancelling && !reportFailed;
    running = false;
    updateControls();
    const auto result = QString(uiText("result"))
        .arg(success ? uiText("success") : (cancelling ? uiText("cancelled") : uiText("failed")))
        .arg(code).arg(elapsed.elapsed() / 1000);
    status->setProperty("resultKey", success ? "success" : (cancelling ? "cancelled" : "failed"));
    status->setProperty("resultCode", code);
    status->setProperty("resultSeconds", elapsed.elapsed() / 1000);
    status->setText(result);
    status->show();
    append("\n" + result + "\n");
    progress->setRange(0, 1000);
    if (success) { progress->setValue(1000); percentage->setText("100.0%"); }
    else if (!total) { progress->setValue(0); percentage->setText("0.0%"); }
    if (cleanup) {
        if (summary.has_count && summary.ended)
            append(QString(uiText("retained")).arg(summary.retained));
        else append(uiText("summary_error"));
        append(uiText("complete_log").arg(reportPath));
    }
    emit jobFinished(success ? 0 : (code ? code : 2));
    if (closeWhenDone || (success && closeOnSuccess && (!cleanup || summary.can_close())))
        QTimer::singleShot(0, this, &QWidget::close);
}

void AstroZipWindow::saveLog() {
    const auto path = QFileDialog::getSaveFileName(this, uiText("save_log"), "AstroZip.log", uiText("log_filter"));
    if (path.isEmpty()) return;
    QSaveFile output(path);
    bool good = output.open(QIODevice::WriteOnly);
    if (good && !reportPath.isEmpty()) {
        QFile full(reportPath);
        good = full.open(QIODevice::ReadOnly);
        while (good && !full.atEnd()) {
            auto bytes = full.read(65536);
            good = full.error() == QFile::NoError && output.write(bytes) == bytes.size();
        }
    } else if (good) {
        const auto bytes = log->toPlainText().toUtf8();
        good = output.write(bytes) == bytes.size();
    }
    if (!good || !output.commit())
        QMessageBox::warning(this, "AstroZip", uiText("save_error"));
}

void AstroZipWindow::closeEvent(QCloseEvent *event) {
    if (!running) { event->accept(); return; }
    event->ignore();
    if (QMessageBox::question(this, "AstroZip", uiText("close_question"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
        closeWhenDone = true;
        cancel();
    }
}

void AstroZipWindow::dragEnterEvent(QDragEnterEvent *event) {
    const auto urls = event->mimeData()->urls();
    if (!running && urls.size() == 1 && urls.front().isLocalFile()) event->acceptProposedAction();
}

void AstroZipWindow::dropEvent(QDropEvent *event) {
    const auto urls = event->mimeData()->urls();
    if (!running && urls.size() == 1 && urls.front().isLocalFile()) {
        selectPath(urls.front().toLocalFile());
        event->acceptProposedAction();
    }
}

void AstroZipWindow::changeShellMenu(bool install) {
#ifdef Q_OS_WIN
    if (running) return;
    refreshMenuState();
    if (menuStateKnown && install == menuInstalled) return;
    const auto directory = QCoreApplication::applicationDirPath();
    const auto script = QDir(directory).filePath("install_shell.ps1");
    if (!QFileInfo(script).isFile()) {
        QMessageBox::warning(this, "AstroZip", uiText("missing_installer"));
        return;
    }
    wchar_t systemDirectory[32768]{};
    const auto length = GetSystemDirectoryW(systemDirectory, 32768);
    if (!length || length >= 32768) {
        QMessageBox::warning(this, "AstroZip", uiText("missing_powershell"));
        return;
    }
    const auto powershell = std::wstring(systemDirectory) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    const auto arguments = std::wstring(L"-NoLogo -NoProfile -ExecutionPolicy Bypass -NoExit -File ") +
        quote_windows_argument(QDir::toNativeSeparators(script).toStdWString()) + L" -app_dir " +
        quote_windows_argument(QDir::toNativeSeparators(directory).toStdWString()) +
        (install ? L" -mode Install" : L" -mode Remove");
    SHELLEXECUTEINFOW execution{};
    execution.cbSize = sizeof(execution);
    execution.fMask = SEE_MASK_NOCLOSEPROCESS;
    execution.hwnd = reinterpret_cast<HWND>(winId());
    execution.lpFile = powershell.c_str();
    execution.lpParameters = arguments.c_str();
    execution.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&execution)) {
        QMessageBox::warning(this, "AstroZip", uiText("installer_error").arg(GetLastError()));
        return;
    }
    if (execution.hProcess) CloseHandle(execution.hProcess);
    // Release the sparse-package identity before Windows installs or removes its registration.
    close();
#else
    (void)install;
#endif
}

void AstroZipWindow::updateMenuButtons() {
    if (!installButton || !removeButton) return;
    installButton->setEnabled(!running && (!menuStateKnown || !menuInstalled));
    removeButton->setEnabled(!running && (!menuStateKnown || menuInstalled));
}

void AstroZipWindow::refreshMenuState() {
#ifdef Q_OS_WIN
    if (!installButton || !removeButton) return;
    const auto result = windows_menu_status();
    menuStateKnown = result.known;
    menuInstalled = result.installed;
    QString description;
    if (!menuStateKnown)
        description = uiText("menu_unknown").arg(result.error);
    else if (menuInstalled)
        description = uiText("menu_installed");
    else
        description = uiText("menu_absent");
    installButton->setToolTip(description);
    removeButton->setToolTip(description);
    updateMenuButtons();
#endif
}

void AstroZipWindow::setupLanguageSelector() {
    languageCombo->addItem(uiText("system"), "system");
    for (const auto &code : UiLanguage::supportedLanguages())
        languageCombo->addItem(UiLanguage::instance().displayName(code), code);
    connect(languageCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (!running && index >= 0) UiLanguage::instance().select(languageCombo->itemData(index).toString());
    });
    connect(&UiLanguage::instance(), &UiLanguage::languageChanged, this, &AstroZipWindow::retranslate);
    retranslate();
}

void AstroZipWindow::retranslate() {
    for (auto *object : findChildren<QObject *>()) {
        const auto key = object->property("textKey").toByteArray();
        if (key.isEmpty()) continue;
        const auto text = uiText(key.constData());
        if (auto *button = qobject_cast<QAbstractButton *>(object)) button->setText(text);
        else if (auto *label = qobject_cast<QLabel *>(object)) label->setText(text);
    }
    for (auto *combo : {operationCombo, checkCombo, deleteCombo}) {
        const QSignalBlocker blocker(combo);
        for (int i = 0; i < combo->count(); ++i) {
            const auto key = combo->itemData(i).toByteArray();
            combo->setItemText(i, uiText(key.constData()));
        }
    }
    pathEdit->setPlaceholderText(uiText("path_hint"));
    autoCloseCheck->setToolTip(uiText("close_hint"));
    {
        const QSignalBlocker blocker(languageCombo);
        languageCombo->setItemText(0, uiText("system"));
        languageCombo->setCurrentIndex(languageCombo->findData(UiLanguage::instance().selection()));
        languageCombo->setAccessibleName(uiText("language"));
    }
    if (running) updateStatus();
    else if (!status->isHidden() && status->property("resultKey").isValid()) {
        const auto key = status->property("resultKey").toByteArray();
        status->setText(uiText("result").arg(uiText(key.constData()))
            .arg(status->property("resultCode").toInt()).arg(status->property("resultSeconds").toLongLong()));
    }
    refreshMenuState();
}
