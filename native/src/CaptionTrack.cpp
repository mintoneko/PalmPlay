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

// Render supported WebVTT spans as text, never as HTML. Decode the six WebVTT
// escapes after removing source markup, so escaped <i> is kept as literal text.
// Reference: https://www.w3.org/TR/webvtt1/#webvtt-cue-text
QString plainWebVtt(QString text) {
    static const QRegularExpression markup(
        R"(<\/?(?:b|i|u|c|v|lang|ruby|rt)(?:\.[^ \t\n.<>]+)*(?:[ \t]+[^<>\n]*)?>|<(?:(?:\d+):)?\d{2}:\d{2}\.\d{3}>)");
    text.remove(markup);
    text.replace("&lt;", "<").replace("&gt;", ">").replace("&nbsp;", QString(QChar(0x00a0)))
        .replace("&lrm;", QString(QChar(0x200e))).replace("&rlm;", QString(QChar(0x200f))).replace("&amp;", "&");
    return text;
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
    static const QRegularExpression webVttHeader(R"(^WEBVTT(?:[ \t]|\n|$))");
    static const QRegularExpression webVttComment(R"(^NOTE(?:[ \t]|\n|$))");
    const bool webVtt=webVttHeader.match(data).hasMatch();
    QList<Cue> parsed;
    for(const auto &part:data.split(split,Qt::SkipEmptyParts)){
        if(webVtt && (webVttHeader.match(part).hasMatch() || webVttComment.match(part).hasMatch()))
            continue;
        const auto lines=part.split('\n');
        for(int i=0;i<lines.size();++i){
            const auto m=timing.match(lines[i].trimmed());
            if(!m.hasMatch())continue;
            const auto a=parseTime(m.captured(1)), b=parseTime(m.captured(2));
            QString body=lines.mid(i+1).join('\n').trimmed();
            if(webVtt) body=plainWebVtt(std::move(body)).trimmed();
            body.truncate(1800);
            if(a>=0&&b>a&&!body.isEmpty())parsed.append({a,b,body});
            break;
        }
        if(parsed.size()>=20000)break;
    }
    if(parsed.isEmpty())return false;
    std::stable_sort(parsed.begin(),parsed.end(),[](const Cue &a,const Cue &b){return a.a<b.a;});
    // Index the latest end time through each cue to skip expired prefixes,
    // including after seeking backward or when end times are out of order.
    qint64 latestEnd=0;
    for (auto &cue : parsed) {
        latestEnd=std::max(latestEnd,cue.b);
        cue.prefixEnd=latestEnd;
    }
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
    const auto end=cues_.cend();
    auto it=std::upper_bound(cues_.cbegin(),end,t,
                             [](qint64 time,const Cue &cue){return time<cue.prefixEnd;});
    for(;it!=end&&it->a<=t&&show.size()<4;++it)
        if(it->b>t)show<<it->text;
    const QString next=show.join('\n');
    if(next!=text_){text_=next;emit changed();}
}
