// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTDOCUMENT_H
#define SCROLLTEXTDOCUMENT_H
#include "scrolltextmotion.h"
#include <QAbstractTextDocumentLayout>
#include <QImage>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextFrame>
#include <vector>
#include <memory>

namespace ScrollText {
// Shared by editor, importer and renderer. Never defer to Qt's file/resource
// loader, including for CSS, local files, data URLs or relative image paths.
class Document : public QTextDocument
{
public:
    using QTextDocument::QTextDocument;
    int blockedResources = 0;
protected:
    QVariant loadResource(int, const QUrl &) override
    {
        ++blockedResources;
        return {};
    }
};

inline void setupDevice(QImage &device)
{
    device.setDotsPerMeterX(qRound(96.0 / .0254));
    device.setDotsPerMeterY(qRound(96.0 / .0254));
}
// Derive a single-line layout without modifying the stored HTML. Paragraph
// and explicit line breaks become separators; every run keeps its char format.
inline void layoutDocument(Document &document, const QString &html, int width, bool horizontal)
{
    document.setDocumentMargin(0);
    if (!horizontal) {
        document.setHtml(html);
        document.setTextWidth(width);
        return;
    }
    Document original;
    original.documentLayout()->setPaintDevice(document.documentLayout()->paintDevice());
    original.setHtml(html);
    document.clear();
    document.setDefaultFont(original.defaultFont());
    QTextOption option = document.defaultTextOption();
    option.setWrapMode(QTextOption::NoWrap);
    document.setDefaultTextOption(option);
    QTextCursor output(&document);
    bool first = true;
    for (auto block = original.begin(); block.isValid(); block = block.next()) {
        if (block.text().trimmed().isEmpty()) continue;
        if (!first) output.insertText(QStringLiteral("   •   "), output.charFormat());
        first = false;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            if (!fragment.isValid() || fragment.charFormat().isImageFormat()) continue;
            QString text = fragment.text();
            text.replace(QChar::LineSeparator, QStringLiteral("   •   "));
            text.replace('\n', QStringLiteral("   •   "));
            text.replace('\t', QStringLiteral("   "));
            output.insertText(text, fragment.charFormat());
        }
    }
    document.setTextWidth(-1);
    (void)document.size();
}
inline QSizeF documentSize(const QString &html, int width, bool horizontal)
{
    QImage device(1, 1, QImage::Format_RGBA8888);
    setupDevice(device);
    Document document;
    document.documentLayout()->setPaintDevice(&device);
    layoutDocument(document, html, width, horizontal);
    return document.size();
}
inline double textHeight(const QString &html, int width)
{
    QImage device(1, 1, QImage::Format_RGBA8888);
    setupDevice(device);
    Document document;
    document.documentLayout()->setPaintDevice(&device);
    document.setDocumentMargin(0);
    document.setHtml(html);
    document.setTextWidth(width);
    return document.size().height();
}

// Qt 6.10 parses absolute CSS letter-spacing but drops it from toHtml(). Use
// temporary, uniquely named anchor wrappers on a clone to identify its runs in
// Qt's generated HTML, then replace those wrappers with spacing spans. No
// handwritten document/table exporter, source mutation or renderer change.
inline QString exportHtml(const QTextDocument &document)
{
    const QString plain = document.toHtml();
    struct Run { int position, length; QTextCharFormat format; };
    std::vector<Run> runs;
    for (auto block = document.begin(); block.isValid(); block = block.next())
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            auto format = fragment.charFormat();
            if (fragment.isValid() && format.hasProperty(QTextFormat::FontLetterSpacing)
                && format.fontLetterSpacingType() == QFont::AbsoluteSpacing
                && format.fontLetterSpacing() != 0)
                runs.push_back({fragment.position(), fragment.length(), format});
        }
    if (runs.empty()) return plain; // Existing serialization stays exact.
    QString prefix = "scrolltext-spacing:";
    while (plain.contains(prefix)) prefix += '-';
    std::unique_ptr<QTextDocument> copy(document.clone());
    for (size_t i = 0; i < runs.size(); ++i) {
        auto format = runs[i].format;
        format.setAnchor(true); format.setAnchorHref(prefix + QString::number(i));
        format.clearProperty(QTextFormat::AnchorName);
        QTextCursor cursor(copy.get()); cursor.setPosition(runs[i].position);
        cursor.setPosition(runs[i].position + runs[i].length, QTextCursor::KeepAnchor);
        cursor.setCharFormat(format);
    }
    QString html = copy->toHtml();
    for (size_t i = 0; i < runs.size(); ++i) {
        const QString anchor = "<a href=\"" + prefix + QString::number(i) + "\">";
        const auto start = html.indexOf(anchor);
        const auto end = html.indexOf("</a>", start);
        if (start < 0 || end < 0) return plain; // Defensive fallback for other Qt exporters.
        html.replace(end, 4, "</span>");
        html.replace(start, anchor.size(), "<span style=\"letter-spacing:"
            + QString::number(runs[i].format.fontLetterSpacing(), 'g', 17) + "px\">");
    }
    return html;
}

// Parse using Qt's HTML subset, then remove image objects and links from the
// parsed document, rather than attempting to sanitize arbitrary HTML by regex.
inline QString importHtml(const QString &html, bool preserveSpacing = false)
{
    Document document;
    document.setHtml(html);
    struct Edit { int position, length; QTextCharFormat format; };
    std::vector<Edit> edits;
    for (QTextBlock block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto fragment = it.fragment();
            if (fragment.isValid()) edits.push_back({fragment.position(), fragment.length(), fragment.charFormat()});
        }
    }
    for (auto it = edits.rbegin(); it != edits.rend(); ++it) {
        QTextCursor cursor(&document);
        cursor.setPosition(it->position);
        cursor.setPosition(it->position + it->length, QTextCursor::KeepAnchor);
        auto format = it->format;
        if (format.isImageFormat()) {
            cursor.insertText(QString(it->length, QChar(' ')), QTextCharFormat());
        } else if (format.isAnchor()) {
            format.setAnchor(false);
            format.clearProperty(QTextFormat::AnchorHref);
            format.clearProperty(QTextFormat::AnchorName);
            cursor.setCharFormat(format);
        }
    }
    // Qt also supports body/table background image URLs.
    std::vector<QTextFrame *> frames{document.rootFrame()};
    while (!frames.empty()) {
        auto *frame = frames.back(); frames.pop_back();
        auto format = frame->frameFormat();
        format.clearProperty(QTextFormat::BackgroundImageUrl);
        frame->setFrameFormat(format);
        for (auto *child : frame->childFrames()) frames.push_back(child);
    }
    return preserveSpacing ? exportHtml(document) : document.toHtml();
}
struct State {
    QString html;
    double speed = 80;
    Shadow shadow;
    Motion motion;
    QString originalHtml = {};
    QByteArray originalBytes = {};
    bool operator==(const State &other) const
    { return html == other.html && speed == other.speed && shadow == other.shadow && motion == other.motion
          && originalHtml == other.originalHtml && originalBytes == other.originalBytes; }
};
} // namespace ScrollText
#endif
