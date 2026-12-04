#pragma once
#include <QCryptographicHash>
#include <QDateTime>
#include <QSettings>
#include <QUrl>
#include <QVariantMap>
#include <algorithm>

// Keep only bounded, hashed file identities. Positions outside the useful part
// of a movie are treated as finished or not yet started.
class ResumeStore {
public:
    explicit ResumeStore(QSettings &settings) : settings_(settings) {}
    bool enabled() const { return settings_.value("resume/enabled", true).toBool(); }
    void setEnabled(bool on) {
        settings_.setValue("resume/enabled", on);
        if (!on) settings_.remove("resume/items");
    }
    qint64 restore(const QUrl &file, qint64 duration) const {
        if (!enabled() || !file.isLocalFile()) return 0;
        const auto entry = settings_.value("resume/items").toMap().value(key(file)).toMap();
        const auto stamp = entry.value("time").toLongLong();
        const auto pos = entry.value("position").toLongLong();
        const auto age = QDateTime::currentSecsSinceEpoch() - stamp;
        return age >= 0 && age < 90 * 86400 && pos >= 4000 && pos < duration - 6000 ? pos : 0;
    }
    void save(const QUrl &file, qint64 duration, qint64 position) {
        if (!enabled() || !file.isLocalFile() || duration <= 0) return;
        auto items = settings_.value("resume/items").toMap();
        const auto now = QDateTime::currentSecsSinceEpoch();
        if (position >= 4000 && position < duration - 6000)
            items.insert(key(file), QVariantMap{{"position", position}, {"time", now}});
        else
            items.remove(key(file));
        while (items.size() > 100) {
            auto oldest = items.begin();
            for (auto i = items.begin(); i != items.end(); ++i)
                if (i.value().toMap().value("time").toLongLong() <
                    oldest.value().toMap().value("time").toLongLong()) oldest = i;
            items.erase(oldest);
        }
        settings_.setValue("resume/items", items);
    }
private:
    static QString key(const QUrl &url) {
        return QString::fromLatin1(QCryptographicHash::hash(url.toEncoded(), QCryptographicHash::Sha256).toHex());
    }
    QSettings &settings_;
};
