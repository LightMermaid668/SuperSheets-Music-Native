#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QMap>
#include <QString>
#include <QVariant>
#include <QtEndian>
#include <cmath>
#include <cstring>

// PeerJS 1.5 uses BinaryPack, which differs from standard MessagePack for
// strings and byte arrays. Bounds are applied before allocating peer input.
namespace PeerBinaryPack {
constexpr qsizetype MaxBytes=8*1024*1024;
constexpr quint32 MaxItems=100000;
constexpr int MaxDepth=32;
constexpr qint64 MaxSafeInteger=9007199254740991LL;

class Encoder {
    QByteArray result;
    QString problem;
    bool append(const QByteArray &bytes) {
        if (bytes.size()>MaxBytes-result.size()) { problem=QStringLiteral("message too large"); return false; }
        result.append(bytes); return true;
    }
    bool byte(quint8 value) { return append(QByteArray(1,char(value))); }
    bool number(quint64 value, int size) {
        char bytes[8]; for (int i=size-1;i>=0;--i) { bytes[i]=char(value & 255); value>>=8; }
        return append(QByteArray(bytes,size));
    }
    bool header(quint32 length, quint8 small, quint8 wide16, quint8 wide32) {
        if (length<16) return byte(small+quint8(length));
        if (length<=65535) return byte(wide16) && number(length,2);
        return byte(wide32) && number(length,4);
    }
    bool integer(qint64 n) {
        if (n < -MaxSafeInteger || n > MaxSafeInteger) { problem=QStringLiteral("integer outside JavaScript safe range"); return false; }
        if (n>=-32 && n<=127) return byte(quint8(n));
        if (n>=0 && n<=255) return byte(0xcc) && number(quint64(n),1);
        if (n>=-128 && n<=127) return byte(0xd0) && number(quint64(n),1);
        if (n>=0 && n<=65535) return byte(0xcd) && number(quint64(n),2);
        if (n>=-32768 && n<=32767) return byte(0xd1) && number(quint64(n),2);
        if (n>=0 && quint64(n)<=0xffffffffULL) return byte(0xce) && number(quint64(n),4);
        if (n>=-2147483648LL && n<=2147483647LL) return byte(0xd2) && number(quint64(n),4);
        return byte(0xd3) && number(quint64(n),8);
    }
    bool value(const QVariant &item,int depth) {
        if (depth>MaxDepth) { problem=QStringLiteral("nesting limit exceeded"); return false; }
        if (!item.isValid() || item.metaType().id()==QMetaType::Nullptr) return byte(0xc0);
        const int type=item.metaType().id();
        if (type==QMetaType::Bool) return byte(item.toBool()?0xc3:0xc2);
        if (type==QMetaType::QString) {
            const auto str=item.toString().toUtf8(); return header(quint32(str.size()),0xb0,0xd8,0xd9) && append(str);
        }
        if (type==QMetaType::QByteArray) {
            const auto data=item.toByteArray(); return header(quint32(data.size()),0xa0,0xda,0xdb) && append(data);
        }
        if (type==QMetaType::Int || type==QMetaType::LongLong || type==QMetaType::Short || type==QMetaType::SChar) return integer(item.toLongLong());
        if (type==QMetaType::UInt || type==QMetaType::ULongLong || type==QMetaType::UShort || type==QMetaType::UChar) {
            const quint64 n=item.toULongLong(); if (n>quint64(MaxSafeInteger)) { problem=QStringLiteral("integer outside JavaScript safe range"); return false; } return integer(qint64(n));
        }
        if (type==QMetaType::Double || type==QMetaType::Float) {
            const double n=item.toDouble();
            if (!std::isfinite(n)) { problem=QStringLiteral("non-finite number"); return false; }
            if (std::trunc(n)==n && n>=-double(MaxSafeInteger) && n<=double(MaxSafeInteger)) return integer(qint64(n));
            quint64 bits; std::memcpy(&bits,&n,sizeof(bits)); return byte(0xcb) && number(bits,8);
        }
        if (type==QMetaType::QVariantList || type==QMetaType::QStringList) {
            const auto list=item.toList(); if (list.size()>MaxItems) { problem=QStringLiteral("too many items"); return false; }
            if (!header(quint32(list.size()),0x90,0xdc,0xdd)) return false;
            for (const auto &entry:list) if (!value(entry,depth+1)) return false; return true;
        }
        if (type==QMetaType::QVariantMap) {
            const auto map=item.toMap(); if (map.size()>MaxItems) { problem=QStringLiteral("too many items"); return false; }
            if (!header(quint32(map.size()),0x80,0xde,0xdf)) return false;
            for (auto it=map.constBegin();it!=map.constEnd();++it) if (!value(it.key(),depth+1) || !value(it.value(),depth+1)) return false; return true;
        }
        problem=QStringLiteral("unsupported value"); return false;
    }
public:
    bool pack(const QVariant &input,QByteArray *output,QString *error) {
        error->clear(); result.clear(); problem.clear(); if (!value(input,0)) { *error=problem; return false; } *output=result; return true;
    }
};

class Decoder {
    QByteArray input;
    qsizetype pos=0;
    quint32 items=0;
    QString problem;
    bool readNumber(int size,quint64 *out) {
        if (size<0 || input.size()-pos<size) { problem=QStringLiteral("truncated message"); return false; }
        quint64 n=0; for (int i=0;i<size;++i) n=(n<<8)|quint8(input[pos++]); *out=n; return true;
    }
    bool readBytes(quint64 size,QByteArray *out) {
        if (size>quint64(MaxBytes) || size>quint64(input.size()-pos)) { problem=QStringLiteral("invalid byte length"); return false; }
        *out=input.mid(pos,qsizetype(size)); pos+=qsizetype(size); return true;
    }
    bool blob(quint64 size,bool string,QVariant *out) {
        QByteArray bytes; if (!readBytes(size,&bytes)) return false;
        if (!string) { *out=bytes; return true; }
        const QString text=QString::fromUtf8(bytes); if (text.toUtf8()!=bytes) { problem=QStringLiteral("invalid UTF-8"); return false; }
        *out=text; return true;
    }
    bool container(quint64 count,bool map,QVariant *out,int depth) {
        if (count>MaxItems || count>quint64(input.size()-pos) || count>MaxItems-items) { problem=QStringLiteral("invalid item count"); return false; }
        items+=quint32(count);
        if (map) {
            QVariantMap values;
            for (quint64 i=0;i<count;++i) {
                QVariant key,entry; if (!value(&key,depth+1) || key.metaType().id()!=QMetaType::QString || !value(&entry,depth+1)) { if (problem.isEmpty()) problem=QStringLiteral("invalid map key"); return false; }
                if (values.contains(key.toString())) { problem=QStringLiteral("duplicate map key"); return false; } values.insert(key.toString(),entry);
            }
            *out=values;
        } else {
            QVariantList values; for (quint64 i=0;i<count;++i) { QVariant entry; if (!value(&entry,depth+1)) return false; values.append(entry); } *out=values;
        }
        return true;
    }
    bool value(QVariant *out,int depth) {
        if (depth>MaxDepth) { problem=QStringLiteral("nesting limit exceeded"); return false; }
        quint64 raw; if (!readNumber(1,&raw)) return false; const quint8 tag=quint8(raw);
        if (tag<0x80) { *out=qint64(tag); return true; }
        if (tag>=0xe0) { *out=qint64(qint8(tag)); return true; }
        if ((tag&0xf0)==0xa0) return blob(tag&15,false,out);
        if ((tag&0xf0)==0xb0) return blob(tag&15,true,out);
        if ((tag&0xf0)==0x90) return container(tag&15,false,out,depth);
        if ((tag&0xf0)==0x80) return container(tag&15,true,out,depth);
        if (tag==0xc0 || tag==0xc1) { *out=QVariant(); return true; }
        if (tag==0xc2 || tag==0xc3) { *out=tag==0xc3; return true; }
        int size=0; bool sign=false, floating=false;
        switch (tag) {
        case 0xcc: size=1; break; case 0xcd: size=2; break; case 0xce: size=4; break; case 0xcf: size=8; break;
        case 0xd0: size=1; sign=true; break; case 0xd1: size=2; sign=true; break; case 0xd2: size=4; sign=true; break; case 0xd3: size=8; sign=true; break;
        case 0xca: size=4; floating=true; break; case 0xcb: size=8; floating=true; break;
        case 0xd8: case 0xda: case 0xdc: case 0xde: size=2; break;
        case 0xd9: case 0xdb: case 0xdd: case 0xdf: size=4; break;
        default: problem=QStringLiteral("unsupported tag"); return false;
        }
        if (!readNumber(size,&raw)) return false;
        if (tag==0xd8 || tag==0xd9) return blob(raw,true,out);
        if (tag==0xda || tag==0xdb) return blob(raw,false,out);
        if (tag==0xdc || tag==0xdd) return container(raw,false,out,depth);
        if (tag==0xde || tag==0xdf) return container(raw,true,out,depth);
        if (floating) {
            double result; if (size==4) { const quint32 bits=quint32(raw); float f; std::memcpy(&f,&bits,4); result=f; } else std::memcpy(&result,&raw,8);
            if (!std::isfinite(result)) { problem=QStringLiteral("non-finite number"); return false; } *out=result; return true;
        }
        qint64 result=0;
        if (sign) { if (size==1) result=qint8(raw); else if (size==2) result=qint16(raw); else if (size==4) result=qint32(raw); else std::memcpy(&result,&raw,8); }
        else { if (raw>quint64(MaxSafeInteger)) { problem=QStringLiteral("integer outside JavaScript safe range"); return false; } result=qint64(raw); }
        if (result < -MaxSafeInteger || result > MaxSafeInteger) { problem=QStringLiteral("integer outside JavaScript safe range"); return false; }
        *out=result; return true;
    }
public:
    bool unpack(const QByteArray &bytes,QVariant *output,QString *error) {
        error->clear(); input=bytes; pos=0; items=0; problem.clear();
        if (bytes.size()>MaxBytes) { *error=QStringLiteral("message too large"); return false; }
        QVariant result; if (!value(&result,0) || pos!=input.size()) { *error=problem.isEmpty()?QStringLiteral("trailing data"):problem; return false; }
        *output=result; return true;
    }
};

// PeerJS divides packed messages larger than 16,300 bytes into packed
// __peerData envelopes. A separate instance must be used for each connection.
constexpr int ChunkMtu=16300;
inline bool frames(const QVariantMap &message, qint64 id, QList<QByteArray> *output, QString *error) {
    if (id<=0 || id>MaxSafeInteger) { *error=QStringLiteral("invalid chunk id"); return false; }
    Encoder encoder; QByteArray bytes;
    if (!encoder.pack(message,&bytes,error)) return false;
    QList<QByteArray> encoded;
    if (bytes.size()<=ChunkMtu) encoded.append(bytes);
    else {
        const int total=int((bytes.size()+ChunkMtu-1)/ChunkMtu);
        for (int index=0;index<total;++index) {
            const QVariantMap chunk{{"__peerData",id},{"n",index},{"total",total},{"data",bytes.mid(qsizetype(index)*ChunkMtu,ChunkMtu)}};
            QByteArray packet; if (!encoder.pack(chunk,&packet,error)) return false; encoded.append(packet);
        }
    }
    *output=encoded; return true;
}

class Reassembler {
public:
    enum class Result { Ready, Pending, Closed, Error };
private:
    struct Chunks { QVector<QByteArray> parts; QVector<bool> seen; int received=0; qsizetype bytes=0; qint64 created=0; };
    QMap<qint64,Chunks> active;
    QElapsedTimer clock;
    Decoder decoder;
public:
    Reassembler() { clock.start(); }
    Result receive(const QByteArray &packet, QVariantMap *message, QString *error) {
        error->clear();
        const qint64 now=clock.elapsed();
        for (auto it=active.begin();it!=active.end();) { if (now-it->created>30000) it=active.erase(it); else ++it; }
        QVariant parsed; if (!decoder.unpack(packet,&parsed,error) || parsed.metaType().id()!=QMetaType::QVariantMap) { if (error->isEmpty()) *error=QStringLiteral("expected map"); return Result::Error; }
        const QVariantMap object=parsed.toMap();
        if (!object.contains("__peerData")) { *message=object; return Result::Ready; }
        const QVariant marker=object.value("__peerData");
        if (marker.metaType().id()==QMetaType::QVariantMap && marker.toMap().value("type").toString()=="close") return Result::Closed;
        if (marker.metaType().id()!=QMetaType::LongLong || object.value("n").metaType().id()!=QMetaType::LongLong || object.value("total").metaType().id()!=QMetaType::LongLong || object.value("data").metaType().id()!=QMetaType::QByteArray) { *error=QStringLiteral("invalid chunk"); return Result::Error; }
        const qint64 id=marker.toLongLong(), index=object.value("n").toLongLong(), total=object.value("total").toLongLong();
        const QByteArray data=object.value("data").toByteArray();
        if (id<=0 || total<1 || total>1024 || index<0 || index>=total || data.isEmpty() || data.size()>ChunkMtu) { *error=QStringLiteral("invalid chunk bounds"); return Result::Error; }
        if (!active.contains(id)) {
            if (active.size()>=8) { *error=QStringLiteral("too many incomplete messages"); return Result::Error; }
            Chunks chunks; chunks.parts.resize(int(total)); chunks.seen.resize(int(total)); chunks.created=now; active.insert(id,chunks);
        }
        auto &chunks=active[id];
        if (chunks.parts.size()!=total || chunks.seen[int(index)] || data.size()>MaxBytes-chunks.bytes) { active.remove(id); *error=QStringLiteral("conflicting chunk"); return Result::Error; }
        chunks.parts[int(index)]=data; chunks.seen[int(index)]=true; ++chunks.received; chunks.bytes+=data.size();
        if (chunks.received!=total) return Result::Pending;
        QByteArray joined; joined.reserve(chunks.bytes); for (const auto &part:chunks.parts) joined.append(part); active.remove(id);
        QVariant complete; if (!decoder.unpack(joined,&complete,error) || complete.metaType().id()!=QMetaType::QVariantMap || complete.toMap().contains("__peerData")) { if (error->isEmpty()) *error=QStringLiteral("invalid assembled message"); return Result::Error; }
        *message=complete.toMap(); return Result::Ready;
    }
};
}
