#pragma once
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTranslator>
#include <QVariant>

// Human-readable catalogs use stable IDs; CLI arguments/protocol are never translated.
class UiLanguage final : public QTranslator {
    Q_OBJECT
  public:
    static UiLanguage &instance();
    QString text(const char *key) const;
    QString displayName(const QString &language) const;
    QString selection() const { return choice; }
    QString effectiveLanguage() const { return effective; }
    bool select(const QString &language);
    static QStringList supportedLanguages();
    static QString resolveSystemLanguage(const QStringList &languages);
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;
    bool isEmpty() const override { return false; }
  signals:
    void languageChanged();
  private:
    explicit UiLanguage(QObject *parent);
    QJsonObject english, catalog, qtCatalog;
    QString choice, effective;
    bool apply(const QString &language);
};
inline QString uiText(const char *key) { return UiLanguage::instance().text(key); }

template <typename T> T *localized(T *widget, const char *key) {
    widget->setProperty("textKey", key);
    widget->setText(uiText(key));
    return widget;
}
