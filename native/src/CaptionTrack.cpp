#include "CaptionTrack.h"
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QStringList>
#include <algorithm>

namespace {
qint64 parseTime(const QString &raw) {
    static const QRegularExpression re(R"(^(?:(\d{1,3}):)?([0-5]\d):([0-5]\d)[,.](\d{3})$)");
    const auto m=re.match(raw);
    return m.hasMatch()?m.captured(1).toLongLong()*3600000+m.captured(2).toInt()*60000+
                        m.captured(3).toInt()*1000+m.captured(4).toInt():-1;
}
}

bool CaptionTrack::load(const QUrl &url) {
    if(!url.isLocalFile()) return false;
    QFile file(url.toLocalFile());
    if(!file.open(QIODevice::ReadOnly)||file.size()>4*1024*1024) return false;
    const QByteArray bytes=file.readAll();
    QStringDecoder decoder(QStringDecoder::encodingForData(bytes).value_or(QStringDecoder::Utf8));
    QString data=decoder(bytes);
    if(decoder.hasError())return false;
    data.replace("\r\n","\n").replace('\r','\n');
    static const QRegularExpression split(R"(\n[ \t]*\n+)");
    static const QRegularExpression timing(R"(^(\S+)\s+-->\s+(\S+))");
    QList<Cue> parsed;
    for(const auto &part:data.split(split,Qt::SkipEmptyParts)){
        const auto lines=part.split('\n');
        for(int i=0;i<lines.size();++i){
            const auto m=timing.match(lines[i].trimmed());
            if(!m.hasMatch())continue;
            const auto a=parseTime(m.captured(1)), b=parseTime(m.captured(2));
            const auto body=lines.mid(i+1).join('\n').trimmed().left(1800);
            if(a>=0&&b>a&&!body.isEmpty())parsed.append({a,b,body});
            break;
        }
        if(parsed.size()>=20000)break;
    }
    if(parsed.isEmpty())return false;
    std::sort(parsed.begin(),parsed.end(),[](const Cue &a,const Cue &b){return a.a<b.a;});
    delay_=0;
    cues_=std::move(parsed);text_.clear();label_=QFileInfo(file.fileName()).fileName();
    emit changed();return true;
}

void CaptionTrack::reset(){
    if(cues_.isEmpty()&&label_.isEmpty())return;
    cues_.clear();text_.clear();label_.clear();delay_=0;emit changed();
}
void CaptionTrack::setDelay(int delay) {
    const int safe = std::clamp(delay, -60000, 60000);
    if (safe == delay_) return;
    delay_ = safe;
    update(lastPosition_);
    emit changed();
}
void CaptionTrack::update(qint64 t){
    lastPosition_=t;
    if(cues_.isEmpty())return;
    t-=delay_;
    QStringList show;
    for(const auto &cue:cues_){
        if(cue.a>t)break;
        if(cue.b>t&&show.size()<4)show<<cue.text;
    }
    const QString next=show.join('\n');
    if(next!=text_){text_=next;emit changed();}
}
