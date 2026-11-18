#pragma once
// 06 · 文件 IO 内核：QTextStream（文本）/QDataStream（二进制）两种往返
#include <QDataStream>
#include <QFile>
#include <QStringList>
#include <QTextStream>
#include <QVector>

namespace FileIo {

// 文本路径：显式 UTF-8 写读（不设 codec 时 QTextStream 用本地编码，跨平台会翻车）
inline bool saveText(const QString &path, const QString &content) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(false);
    out << content;
    return true;
}

inline QString loadText(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    return in.readAll();
}

// 二进制载荷：版本号写进头部，读取前核对（QDataStream 的 setVersion 决定字段编码规则）
struct BinaryBlob {
    qint32 magic = 0x4D455348;  // 'MESH'
    double value = 0.0;
    QStringList items;
};

inline bool saveBinary(const QString &path, const BinaryBlob &b) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QDataStream out(&f);
    out.setVersion(QDataStream::Qt_6_0);
    out << b.magic << b.value << b.items;
    return true;
}

inline bool loadBinary(const QString &path, BinaryBlob &b) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QDataStream in(&f);
    in.setVersion(QDataStream::Qt_6_0);
    in >> b.magic >> b.value >> b.items;
    return f.error() == QFileDevice::NoError;
}

}  // namespace FileIo
