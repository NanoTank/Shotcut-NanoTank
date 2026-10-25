// Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SCROLLTEXTDOCUMENT_H
#define SCROLLTEXTDOCUMENT_H
#include "scrolltextshadow.h"
#include <QAbstractTextDocumentLayout>
#include <QImage>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextFrame>
#include <vector>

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

// Parse using Qt's HTML subset, then remove image objects and links from the
// parsed document, rather than attempting to sanitize arbitrary HTML by regex.
inline QString importHtml(const QString &html)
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
    return document.toHtml();
}
struct State {
    QString html;
    double speed = 80;
    Shadow shadow;
    bool operator==(const State &other) const
    { return html == other.html && speed == other.speed && shadow == other.shadow; }
};
} // namespace ScrollText
#endif
