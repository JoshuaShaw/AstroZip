#pragma once
#include "../gui/gui_cleanup_summary.hpp"
#include "job_cancellation.hpp"
#include <QElapsedTimer>
#include <QFile>
#include <QMainWindow>
#include <QProcess>
#include <QStringConverter>
#include <QTimer>
#include <memory>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QMessageBox;

// Shared desktop front end: conversion and deletion decisions stay in the CLI.
class AstroZipWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit AstroZipWindow(QString executable, QWidget *parent = nullptr);
    void selectPath(const QString &path, int operation = -1);
    void startJob(bool automatic = false);
    bool isRunning() const { return running; }
    QString cleanupLogPath() const { return reportPath; }
  signals:
    void jobFinished(int code);
  protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
  private:
    QComboBox *languageCombo = nullptr;
    void setupLanguageSelector();
    void retranslate();
    QString cli;
    QLineEdit *pathEdit;
    QComboBox *operationCombo, *checkCombo, *deleteCombo;
    QCheckBox *deleteCheck, *profileCheck, *previewCheck, *autoCloseCheck;
    QSpinBox *threads, *jobs;
    QPushButton *startButton, *cancelButton, *browseButton, *saveButton;
    QPushButton *installButton = nullptr, *removeButton = nullptr;
    QLabel *status, *percentage;
    QProgressBar *progress;
    QPlainTextEdit *log;
    QProcess process;
    QTimer ticker;
    QTimer menuTicker;
    QElapsedTimer elapsed;
    QStringDecoder decoder{QStringDecoder::Utf8};
    QByteArray pending;
    QFile report;
    QString reportPath;
    GuiCleanupSummary summary;
    JobCancellation cancellation;
    QMessageBox *prompt = nullptr;
    bool running = false, cancelling = false, cleanup = false, preview = false;
    bool closeOnSuccess = false, closeWhenDone = false, reportFailed = false;
    bool menuStateKnown = false, menuInstalled = false;
    quint64 completed = 0, total = 0;
    void updateControls();
    void browse();
    void cancel();
    void receive();
    void observe(const QByteArray &line);
    void ask(const QString &question);
    void finish(int code, QProcess::ExitStatus exitStatus);
    void append(const QString &text);
    void saveLog();
    void updateStatus();
    void changeShellMenu(bool install);
    void refreshMenuState();
    void updateMenuButtons();
};
