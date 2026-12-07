#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringList>

// Entries are library file names, never arbitrary paths.
class Setlists {
    QString filePath;
    QMap<QString,QStringList> lists;
    bool ready=false;
    static bool validName(const QString &name) { return !name.trimmed().isEmpty() && name==name.trimmed() && name.size()<=100; }
    static bool validEntry(const QString &name) {
        static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{64}-.+$"));
        return name.size()<=255 && !name.contains('/') && !name.contains('\\') && pattern.match(name).hasMatch();
    }
    bool write(const QMap<QString,QStringList> &next, QString *error) {
        if (!ready) { *error=QObject::tr("セットリストを読み込めないため変更できません。"); return false; }
        if (!QDir().mkpath(QFileInfo(filePath).absolutePath())) { *error=QObject::tr("保存先を作成できません。"); return false; }
        QJsonObject root;
        for (auto it=next.cbegin();it!=next.cend();++it) root.insert(it.key(),QJsonArray::fromStringList(it.value()));
        const QByteArray data=QJsonDocument(root).toJson(); QSaveFile file(filePath);
        if (!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit()) { *error=QObject::tr("セットリストを保存できません: ")+file.errorString(); return false; }
        lists=next; return true;
    }
public:
    explicit Setlists(const QString &path) : filePath(path) {}
    bool load(QString *error) {
        ready=false; QFile file(filePath);
        if (!file.exists()) { lists.clear(); ready=true; return true; }
        if (!file.open(QIODevice::ReadOnly)) { *error=QObject::tr("セットリストを読み込めません: ")+file.errorString(); return false; }
        QJsonParseError parse; const auto document=QJsonDocument::fromJson(file.readAll(),&parse);
        if (parse.error!=QJsonParseError::NoError || !document.isObject()) { *error=QObject::tr("セットリストのデータが不正です。"); return false; }
        QMap<QString,QStringList> next; const auto root=document.object();
        for (auto it=root.constBegin();it!=root.constEnd();++it) {
            if (!validName(it.key()) || !it.value().isArray()) { *error=QObject::tr("セットリストのデータが不正です。"); return false; }
            QStringList entries;
            for (const auto &entry:it.value().toArray()) {
                if (!entry.isString() || !validEntry(entry.toString())) { *error=QObject::tr("セットリストのデータが不正です。"); return false; }
                entries.append(entry.toString());
            }
            next.insert(it.key(),entries);
        }
        lists=next; ready=true; return true;
    }
    QStringList names() const { return lists.keys(); }
    QStringList entries(const QString &name) const { return lists.value(name); }
    bool create(const QString &name, QString *error) {
        if (!validName(name) || lists.contains(name)) { *error=QObject::tr("空の名前や既存の名前は使えません。"); return false; }
        auto next=lists; next.insert(name,{}); return write(next,error);
    }
    bool rename(const QString &name, const QString &replacement, QString *error) {
        if (!lists.contains(name) || !validName(replacement) || (name!=replacement && lists.contains(replacement))) { *error=QObject::tr("空の名前や既存の名前は使えません。"); return false; }
        if (name==replacement) return true;
        auto next=lists; const auto entries=next.take(name); next.insert(replacement,entries); return write(next,error);
    }
    bool removeList(const QString &name, QString *error) {
        if (!lists.contains(name)) { *error=QObject::tr("セットリストが見つかりません。"); return false; }
        auto next=lists; next.remove(name); return write(next,error);
    }
    bool add(const QString &name, const QString &entry, QString *error) {
        if (!lists.contains(name) || !validEntry(entry)) { *error=QObject::tr("楽譜を追加できません。"); return false; }
        auto next=lists; next[name].append(entry); return write(next,error);
    }
    bool remove(const QString &name, int index, QString *error) {
        if (!lists.contains(name) || index<0 || index>=lists.value(name).size()) { *error=QObject::tr("楽譜をリストから外せません。"); return false; }
        auto next=lists; next[name].removeAt(index); return write(next,error);
    }
    bool move(const QString &name, int from, int to, QString *error) {
        if (!lists.contains(name) || from<0 || to<0 || from>=lists.value(name).size() || to>=lists.value(name).size()) { *error=QObject::tr("順番を変更できません。"); return false; }
        auto next=lists; next[name].move(from,to); return write(next,error);
    }
};
