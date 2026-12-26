#include "language.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QLocale>
#include <QSettings>
#include <stdexcept>

static void initializeCatalogResources() {
    static const bool initialized = [] { Q_INIT_RESOURCE(translations); return true; }();
    (void)initialized;
}

namespace {
QJsonObject loadCatalog(const QString &code) {
    initializeCatalogResources();
    QFile file(":/i18n/" + code + ".json");
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot open embedded language catalog");
    QJsonParseError error;
    auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject() ||
        !document.object().value("strings").isObject())
        throw std::runtime_error("Invalid embedded language catalog");
    return document.object();
}
}

UiLanguage &UiLanguage::instance() {
    static auto *language = new UiLanguage(QCoreApplication::instance());
    return *language;
}

UiLanguage::UiLanguage(QObject *parent) : QTranslator(parent) {
    initializeCatalogResources();
    english = loadCatalog("en").value("strings").toObject();
    apply(QSettings().value("ui/language", "system").toString());
    QCoreApplication::installTranslator(this);
}

QStringList UiLanguage::supportedLanguages() {
    initializeCatalogResources();
    QFile file(":/i18n/languages.json");
    if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error("Missing language registry");
    const auto entries = QJsonDocument::fromJson(file.readAll()).object().value("languages").toArray();
    QStringList codes;
    for (const auto &entry : entries) codes.append(entry.toObject().value("code").toString());
    return codes;
}

QString UiLanguage::resolveSystemLanguage(const QStringList &languages) {
    const auto codes = supportedLanguages();
    for (const auto &language : languages) {
        const QLocale locale(language);
        for (const auto &code : codes) {
            const QLocale candidate(code);
            if (candidate.language() != locale.language()) continue;
            if (locale.language() == QLocale::Chinese && candidate.script() != locale.script()) continue;
            return code;
        }
    }
    return "en";
}

bool UiLanguage::apply(const QString &language) {
    choice = supportedLanguages().contains(language) ? language : "system";
    effective = choice == "system" ? resolveSystemLanguage(QLocale::system().uiLanguages()) : choice;
    const auto document = loadCatalog(effective);
    catalog = document.value("strings").toObject();
    qtCatalog = document.value("qt").toObject();
    return true;
}

bool UiLanguage::select(const QString &language) {
    if (language != "system" && !supportedLanguages().contains(language)) return false;
    QCoreApplication::removeTranslator(this);
    apply(language);
    QCoreApplication::installTranslator(this);
    QSettings().setValue("ui/language", choice);
    emit languageChanged();
    return true;
}

QString UiLanguage::text(const char *key) const {
    const auto id = QString::fromLatin1(key);
    const auto translated = catalog.value(id).toString();
    return translated.isEmpty() ? english.value(id).toString(id) : translated;
}

QString UiLanguage::translate(const char *context, const char *sourceText, const char *, int) const {
    // Minimal Qt-owned dialog controls; unknown Qt messages retain Qt's English source text.
    return qtCatalog.value(QString::fromLatin1(context)).toObject()
        .value(QString::fromUtf8(sourceText)).toString();
}

QString UiLanguage::displayName(const QString &language) const {
    QFile file(":/i18n/languages.json");
    if (!file.open(QIODevice::ReadOnly)) return language;
    const auto entries = QJsonDocument::fromJson(file.readAll()).object().value("languages").toArray();
    for (const auto &entry : entries) {
        const auto item = entry.toObject();
        if (item.value("code").toString() == language) return item.value("name").toString();
    }
    return language;
}
