// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTHTML_H
#define SCROLLTEXTHTML_H
#include "scrolltextdocument.h"
#include <QRegularExpression>
#include <QSet>
#include <QStringConverter>
#include <QMap>

namespace ScrollText {
struct HtmlImport {
    QString html;
    QStringList losses;
};
namespace Html {
struct Range { qsizetype start, length; };
struct Tag {
    QString name;
    qsizetype start, end;
    bool closing;
    QList<Range> styles;
    QMap<QString, QString> attributes;
};
// Lex HTML boundaries, not its semantics. Qt remains the actual HTML parser
// and resource gate. Quoted '>', comments and raw script/style text are handled.
inline QList<Tag> tags(const QString &html, QList<Range> &css)
{
    QList<Tag> result;
    qsizetype i = 0;
    while ((i = html.indexOf('<', i)) >= 0) {
        if (html.mid(i, 4) == "<!--") {
            auto end = html.indexOf("-->", i + 4); i = end < 0 ? html.size() : end + 3; continue;
        }
        Tag tag; tag.start = i++; tag.closing = i < html.size() && html[i] == '/';
        if (tag.closing) ++i;
        auto name = i;
        while (i < html.size() && (html[i].isLetterOrNumber() || html[i] == '-')) ++i;
        tag.name = html.mid(name, i - name).toLower();
        while (i < html.size() && html[i] != '>') {
            if (html[i].isSpace() || html[i] == '/') { ++i; continue; }
            auto attr = i;
            while (i < html.size() && !html[i].isSpace() && html[i] != '=' && html[i] != '>') ++i;
            const auto attribute = html.mid(attr, i - attr).toLower();
            while (i < html.size() && html[i].isSpace()) ++i;
            if (i >= html.size() || html[i] != '=') continue;
            ++i; while (i < html.size() && html[i].isSpace()) ++i;
            QChar quote;
            if (i < html.size() && (html[i] == '\'' || html[i] == '"')) quote = html[i++];
            const auto value = i;
            while (i < html.size() && (quote.isNull() ? !html[i].isSpace() && html[i] != '>' : html[i] != quote)) ++i;
            if (attribute == "style") { tag.styles.append({value, i - value}); css.append({value, i - value}); }
            tag.attributes.insert(attribute, html.mid(value, i - value));
            if (!quote.isNull() && i < html.size()) ++i;
        }
        if (i >= html.size()) break; // Leave malformed tails to Qt, no guessed diagnosis.
        tag.end = ++i; result.append(tag);
        if (!tag.closing && (tag.name == "script" || tag.name == "style")) {
            const auto end = html.indexOf("</" + tag.name, i, Qt::CaseInsensitive);
            if (end < 0) break;
            if (tag.name == "style") css.append({i, end - i});
            i = end;
        }
    }
    return result;
}
struct Declaration { Range whole; QString property, value; };
inline QList<Declaration> declarations(const QString &html, Range range)
{
    QList<Declaration> result;
    const auto text = html.mid(range.start, range.length);
    qsizetype start = 0; int parens = 0; QChar quote;
    for (qsizetype i = 0; i <= text.size(); ++i) {
        QChar c = i < text.size() ? text[i] : QChar(';');
        if (!quote.isNull()) {
            if (c == '\\') ++i;
            else if (c == quote) quote = {};
            continue;
        }
        if (c == '\'' || c == '"') { quote = c; continue; }
        if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            auto end = text.indexOf("*/", i + 2); if (end < 0) break;
            i = end + 1; continue;
        }
        if (c == '(') ++parens;
        if (c == ')') --parens;
        if (!parens && (c == ';' || c == '{' || c == '}')) {
            if (c != '{') {
                const auto part = text.mid(start, i - start);
                static const QRegularExpression declaration(
                    "^\\s*([a-zA-Z-]+)\\s*:\\s*([^{}]+?)\\s*$");
                auto match = declaration.match(part);
                if (match.hasMatch()) result.append({{range.start + start, i - start},
                    match.captured(1).toLower(), match.captured(2).trimmed()});
            }
            start = i + 1;
        }
    }
    return result;
}
inline bool visibleMarker(const QString &html, const QColor &marker)
{
    Document probe; probe.setHtml(html);
    for (auto block = probe.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it)
            if (!it.fragment().text().trimmed().isEmpty()
                && it.fragment().charFormat().foreground().color() == marker) return true;
    return false;
}
} // namespace Html

// Decode declared encodings explicitly. Qt's encodingForHtml silently falls
// back to UTF-8 for unsupported names; that corrupted legacy encoded imports.
// Windows-1252 is a small fixed mapping and needs no additional codec library.
inline bool decodeHtml(const QByteArray &bytes, QString &text)
{
    QString charset;
    QList<Html::Range> ignored;
    for (const auto &tag : Html::tags(QString::fromLatin1(bytes), ignored)) {
        if (tag.name != "meta" || tag.closing) continue;
        charset = tag.attributes.value("charset");
        if (charset.isEmpty() && tag.attributes.value("http-equiv").compare("content-type", Qt::CaseInsensitive) == 0) {
            static const QRegularExpression declaration("charset\\s*=\\s*['\"]?([a-zA-Z0-9_-]+)", QRegularExpression::CaseInsensitiveOption);
            charset = declaration.match(tag.attributes.value("content")).captured(1);
        }
        if (!charset.isEmpty()) break;
    }
    const bool bom = bytes.startsWith(QByteArray::fromHex("efbbbf"))
        || bytes.startsWith(QByteArray::fromHex("fffe")) || bytes.startsWith(QByteArray::fromHex("feff"))
        || bytes.startsWith(QByteArray::fromHex("0000feff"));
    if (!bom && (charset.compare("windows-1252", Qt::CaseInsensitive) == 0
                  || charset.compare("cp1252", Qt::CaseInsensitive) == 0)) {
        static const ushort mapping[32] = {0x20ac,0,0x201a,0x0192,0x201e,0x2026,0x2020,0x2021,
            0x02c6,0x2030,0x0160,0x2039,0x0152,0,0x017d,0,0,0x2018,0x2019,0x201c,0x201d,0x2022,
            0x2013,0x2014,0x02dc,0x2122,0x0161,0x203a,0x0153,0,0x017e,0x0178};
        text.clear(); text.reserve(bytes.size());
        for (unsigned char c : bytes) {
            if (c >= 0x80 && c <= 0x9f) {
                if (!mapping[c - 0x80]) return false;
                text.append(QChar(mapping[c - 0x80]));
            } else text.append(QChar(c));
        }
        return true;
    }
    const auto encoding = bom ? QStringConverter::encodingForHtml(bytes)
        : charset.isEmpty() ? std::optional<QStringConverter::Encoding>(QStringConverter::Utf8)
                            : QStringConverter::encodingForName(charset.toLatin1().constData());
    if (!encoding) return false;
    QStringDecoder decoder(*encoding);
    text = decoder(bytes);
    return !decoder.hasError();
}

inline HtmlImport importWithReport(const QString &original)
{
    QList<Html::Range> css;
    const auto tags = Html::tags(original, css);
    QString prepared = original;
    // Qt 6.10 ignores these HTML semantics. Supported outer wrappers retain
    // original tags, attributes and CSS selectors; inner explicit styles win.
    for (auto it = tags.crbegin(); it != tags.crend(); ++it) {
        QString open, close;
        if (it->name == "del") { open = "<s>"; close = "</s>"; }
        if (it->name == "ins") { open = "<u>"; close = "</u>"; }
        if (it->name == "mark") { open = "<span style='background-color:yellow;color:black'>"; close = "</span>"; }
        if (!open.isEmpty()) prepared.insert(it->closing ? it->end : it->start, it->closing ? close : open);
    }
    HtmlImport result{importHtml(prepared, true), {}};
    QColor marker("#010203");
    // A source may legitimately use our diagnostic color. Never mistake that
    // existing text for a successful selector probe.
    for (QRgb rgb = marker.rgb(); Html::visibleMarker(original, marker); ) marker = QColor(++rgb);
    QList<Html::Declaration> declarations;
    for (auto range : css) declarations.append(Html::declarations(original, range));
    const QSet<QString> unsupported{"text-shadow", "letter-spacing", "opacity",
        "display", "position", "font-size"};
    QStringList properties;
    for (const auto &declaration : declarations)
        if (unsupported.contains(declaration.property) && !properties.contains(declaration.property))
            properties.append(declaration.property);
    for (const auto &property : properties) {
        bool ambiguousReset = false;
        for (const auto &declaration : declarations)
            ambiguousReset |= declaration.property == "all"
                || (property == "font-size" && declaration.property == "font");
        if (ambiguousReset) continue; // Do not guess across shorthand/reset cascades.
        QString probe = original;
        bool candidate = false;
        for (auto it = declarations.crbegin(); it != declarations.crend(); ++it) {
            if (it->property != property) continue;
            QString value = it->value.toLower(); value.remove(QRegularExpression("\\s*!important\\s*$"));
            bool lost = false;
            static const QRegularExpression relativeSize("^(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(em|rem|%|vw|vh|vmin|vmax)$");
            static const QRegularExpression spacing("^([+-]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+))(em|rem)$");
            if (property == "font-size") lost = relativeSize.match(value).hasMatch() && value != "100%" && value != "1em";
            else if (property == "letter-spacing") {
                auto match = spacing.match(value);
                lost = match.hasMatch() && match.captured(1).toDouble() != 0;
            }
            else if (property == "opacity") { bool ok; double n = value.toDouble(&ok); lost = ok && n >= 0 && n < 1; }
            else if (property == "display") lost = QStringList{"flex", "inline-flex", "grid", "inline-grid"}.contains(value);
            else if (property == "position") lost = QStringList{"absolute", "fixed", "sticky"}.contains(value);
            else if (property == "text-shadow") {
                // Conservative single-shadow syntax. Complex/invalid values
                // are left undiagnosed instead of guessing about their effect.
                static const QRegularExpression shadow("^([+-]?[0-9.]+px)\\s+([+-]?[0-9.]+px)(?:\\s+([0-9.]+px))?\\s+(#[a-f0-9]{3,8}|[a-z]+)$");
                auto match = shadow.match(value);
                const QColor color(match.captured(4));
                lost = match.hasMatch() && color.isValid() && color.alpha() > 0;
            }
            candidate |= lost;
            // Only report declarations whose selector reaches actual text in Qt.
            // Replace neutral/overriding declarations too, avoiding warnings for
            // overridden or unused rules. Unrecognized syntax is not diagnosed.
            probe.replace(it->whole.start, it->whole.length,
                          "color:" + (lost ? marker.name() : QString("#000000")));
        }
        if (candidate && Html::visibleMarker(probe, marker)) result.losses.append(property);
    }
    Document parsed; parsed.setHtml(original);
    bool images = false, links = false;
    for (auto block = parsed.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            auto format = it.fragment().charFormat();
            images |= format.isImageFormat();
            links |= format.isAnchor() && !format.anchorHref().isEmpty();
        }
    if (images) result.losses.append("img");
    if (links) result.losses.append("a[href]");
    // A counted resource request was actually blocked, not merely a URL found
    // in a comment, unused rule, or unrelated text.
    if (parsed.blockedResources) result.losses.append("external-resource");
    return result;
}
} // namespace ScrollText
#endif
