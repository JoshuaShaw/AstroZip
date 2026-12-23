#include "qt_window.hpp"
#include <QCheckBox>
#include <QApplication>
#include <QAction>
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
#include <QMenuBar>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSpinBox>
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
// One chooser accepts either a file or the currently selected directory.
class SourceDialog : public QFileDialog {
  public:
    QString selectedPath;
    explicit SourceDialog(QWidget *parent, const QString &directory)
        : QFileDialog(parent, "Choose a file or folder", directory) {
        setOption(QFileDialog::DontUseNativeDialog);
        setFileMode(QFileDialog::AnyFile);
        setLabelText(QFileDialog::Accept, "Select");
        setNameFilter("All files (*)");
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
    pathEdit->setPlaceholderText("Choose or drop a file or folder");
    pathEdit->setMinimumWidth(120);
    pathEdit->setAcceptDrops(false);
    browseButton = new QPushButton("Browse...");
    browseButton->setObjectName("browse");
    sourceRow->addWidget(pathEdit, 1);
    sourceRow->addWidget(browseButton);
    layout->addLayout(sourceRow);
    auto *options = new QGridLayout;
    operationCombo = new QComboBox;
    operationCombo->setObjectName("operation");
    operationCombo->addItems({"Compress to .az", "Decompress .az", "Verify & delete .az files",
                             "Verify & delete original files"});
    checkCombo = new QComboBox;
    checkCombo->setObjectName("verification");
    checkCombo->addItems({"Quick (samples)", "Normal (digests)", "Full (decode + compare)"});
    options->addWidget(new QLabel("Operation"), 0, 0);
    options->addWidget(new QLabel("Existing-pair checks"), 0, 1);
    options->addWidget(operationCombo, 1, 0);
    options->addWidget(checkCombo, 1, 1);
    deleteCheck = new QCheckBox("Delete source after check");
    deleteCheck->setObjectName("deleteSource");
    deleteCheck->setChecked(true);
    deleteCombo = new QComboBox;
    deleteCombo->setObjectName("deletionTiming");
    deleteCombo->addItems({"After batch", "After each file"});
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
    profileCheck = new QCheckBox("Profile log");
    profileCheck->setObjectName("profile");
    limits->addWidget(new QLabel("Threads"));
    limits->addWidget(threads);
    limits->addWidget(new QLabel("File jobs"));
    limits->addWidget(jobs);
    limits->addWidget(profileCheck);
    limits->addWidget(new QLabel("0 = auto"));
    layout->addLayout(limits);
    auto *tools = new QHBoxLayout;
    previewCheck = new QCheckBox("Preview only");
    previewCheck->setObjectName("preview");
    saveButton = new QPushButton("Save log...");
    saveButton->setObjectName("saveLog");
    tools->addWidget(previewCheck);
    tools->addStretch();
    tools->addWidget(saveButton);
#ifdef Q_OS_WIN
    installButton = new QPushButton("Install menu");
    installButton->setObjectName("installMenu");
    removeButton = new QPushButton("Remove menu");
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
    autoCloseCheck = new QCheckBox("Close on success");
    autoCloseCheck->setObjectName("closeOnSuccess");
    autoCloseCheck->setToolTip("Close after successful conversion or verified cleanup. Does not control menu installation/removal.");
    autoCloseCheck->setChecked(true);
    layout->addWidget(autoCloseCheck);
    auto *actions = new QHBoxLayout;
    startButton = new QPushButton("Start");
    startButton->setObjectName("start");
    startButton->setDefault(true);
    cancelButton = new QPushButton("Cancel");
    cancelButton->setObjectName("cancel");
    actions->addWidget(startButton);
    actions->addWidget(cancelButton);
    layout->addLayout(actions);
    setCentralWidget(body);
    resize(560, 380);
    auto *fileMenu = menuBar()->addMenu("File");
    auto *quit = fileMenu->addAction("Quit");
    quit->setMenuRole(QAction::QuitRole);
    quit->setShortcut(QKeySequence::Quit);
    connect(quit, &QAction::triggered, this, &QWidget::close);
    auto *helpMenu = menuBar()->addMenu("Help");
    auto *about = helpMenu->addAction("About AstroZip");
    about->setMenuRole(QAction::AboutRole);
    connect(about, &QAction::triggered, this, [this] {
        QMessageBox::about(this, "AstroZip", "AstroZip 1.4.0-dev\nAZ archive format 1.2\n"
            "Copyright (c) 2026 Joshua Shaw (Y. Xiao) and Contributors\n"
            "AstroZip: MIT license.\nThis interface uses shared Qt 6 Core, Gui and Widgets under LGPLv3.\n"
            "See the accompanying license notices and README-Desktop.md.");
    });
    auto *aboutQt = helpMenu->addAction("About Qt");
    aboutQt->setMenuRole(QAction::AboutQtRole);
    connect(aboutQt, &QAction::triggered, qApp, &QApplication::aboutQt);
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
            append("\nERROR: " + process.errorString() + "\n");
            finish(7, QProcess::CrashExit);
        }
    });
    ticker.setInterval(250);
    connect(&ticker, &QTimer::timeout, this, &AstroZipWindow::updateStatus);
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
        QMessageBox::warning(this, "AstroZip", "Choose an existing file or folder first.");
        return;
    }
    if (!QFileInfo(cli).isExecutable()) {
        QMessageBox::warning(this, "AstroZip", "The bundled astrozip command-line program is missing or not executable.");
        return;
    }
    const int op = operationCombo->currentIndex();
    cleanup = op >= 2;
    if (automatic && cleanup) return; // Explorer cleanup actions must always wait for Start.
    preview = previewCheck->isChecked();
    if (!automatic && !cleanup && !preview && deleteCheck->isChecked() &&
        QMessageBox::question(this, "AstroZip - source deletion",
            op == 1 ? "After successful conversion, delete the source .az archives?"
                    : "After successful conversion, delete the original source files?",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
    reportPath.clear();
    if (cleanup) {
        QTemporaryFile temporary(QDir::tempPath() + "/AstroZip-cleanup-XXXXXX.log");
        if (!temporary.open()) {
            QMessageBox::warning(this, "AstroZip", "Cannot create the complete cleanup log; no operation was started.");
            return;
        }
        temporary.setAutoRemove(false);
        reportPath = temporary.fileName();
        temporary.close();
        report.setFileName(reportPath);
        if (!report.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QFile::remove(reportPath);
            reportPath.clear();
            QMessageBox::warning(this, "AstroZip", "Cannot open the complete cleanup log; no operation was started.");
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
    status->setText("Scanning / checking inputs...");
    progress->setRange(0, 0);
    percentage->setText("...");
    if (cleanup) append("Complete cleanup log: " + reportPath + "\n");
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
        append("\nERROR: complete cleanup log could not be written. Cancelling safely.\n");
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
    prompt = new QMessageBox(QMessageBox::Question, "AstroZip - confirmation required", question,
                            QMessageBox::Yes | QMessageBox::No, this);
    prompt->setDefaultButton(QMessageBox::No);
    prompt->setWindowModality(Qt::WindowModal);
    prompt->setAttribute(Qt::WA_DeleteOnClose);
    connect(prompt, &QMessageBox::finished, this, [this](int answer) {
        prompt = nullptr;
        if (process.state() != QProcess::NotRunning) {
            const bool yes = answer == QMessageBox::Yes && !cancelling;
            process.write(yes ? "y\n" : "n\n");
            append(yes ? "\n[Answer: Yes]\n" : "\n[Answer: No]\n");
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
        append("\nWARNING: cancellation could not be delivered; waiting for the engine.\n");
    cancelButton->setEnabled(false);
    updateStatus();
}

void AstroZipWindow::updateStatus() {
    if (!running) return;
    status->setText((cancelling ? QString("Cancelling safely... ") : QString("Working... ")) +
        (total ? QString("%1 / %2 files; ").arg(completed).arg(total) : QString()) +
        QString::number(elapsed.elapsed() / 1000) + " s elapsed");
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
    const auto result = QString("%1; exit code %2; elapsed %3 s")
        .arg(success ? "Completed successfully" : (cancelling ? "Cancelled" : "Operation failed"))
        .arg(code).arg(elapsed.elapsed() / 1000);
    status->setText(result);
    status->show();
    append("\n" + result + "\n");
    progress->setRange(0, 1000);
    if (success) { progress->setValue(1000); percentage->setText("100.0%"); }
    else if (!total) { progress->setValue(0); percentage->setText("0.0%"); }
    if (cleanup) {
        if (summary.has_count && summary.ended)
            append(QString("Retained / not processed: %1\n").arg(summary.retained));
        else append("WARNING: cleanup summary is incomplete. Review the complete log.\n");
        append("Complete cleanup log: " + reportPath + "\n");
    }
    emit jobFinished(success ? 0 : (code ? code : 2));
    if (closeWhenDone || (success && closeOnSuccess && (!cleanup || summary.can_close())))
        QTimer::singleShot(0, this, &QWidget::close);
}

void AstroZipWindow::saveLog() {
    const auto path = QFileDialog::getSaveFileName(this, "Save log", "AstroZip.log", "Log files (*.log);;All files (*)");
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
        QMessageBox::warning(this, "AstroZip", "The log could not be saved.");
}

void AstroZipWindow::closeEvent(QCloseEvent *event) {
    if (!running) { event->accept(); return; }
    event->ignore();
    if (QMessageBox::question(this, "AstroZip", "Cancel safely and close after the operation stops?",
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
        QMessageBox::warning(this, "AstroZip", "install_shell.ps1 is missing beside the GUI executable.");
        return;
    }
    wchar_t systemDirectory[32768]{};
    const auto length = GetSystemDirectoryW(systemDirectory, 32768);
    if (!length || length >= 32768) {
        QMessageBox::warning(this, "AstroZip", "Cannot locate Windows PowerShell.");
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
        QMessageBox::warning(this, "AstroZip", "Could not start the menu installer. Windows error " +
                             QString::number(GetLastError()));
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
        description = "Could not check Explorer menu registration (Windows error " +
            QString::number(result.error) + "). You can install or remove it manually.";
    else if (menuInstalled)
        description = "AstroZip Explorer menu is registered for this user. Remove it before installing from another folder.";
    else
        description = "AstroZip Explorer menu is not registered for this user.";
    installButton->setToolTip(description);
    removeButton->setToolTip(description);
    updateMenuButtons();
#endif
}
