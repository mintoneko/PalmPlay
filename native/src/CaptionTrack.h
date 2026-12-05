#pragma once
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

class CaptionTrack final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY changed)
    Q_PROPERTY(int delay READ delay WRITE setDelay NOTIFY changed)
    Q_PROPERTY(QString label READ label NOTIFY changed)
public:
    using QObject::QObject;
    QString text() const { return text_; }
    QString label() const { return label_; }
    int delay() const { return delay_; }
    void setDelay(int delay);
    Q_INVOKABLE bool load(const QUrl &file);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void update(qint64 position);
signals:
    void changed();
private:
    struct Cue { qint64 a,b; QString text; qint64 prefixEnd=0; };
    QList<Cue> cues_;
    QString text_,label_;
    int delay_=0;
    qint64 lastPosition_=0;
};
