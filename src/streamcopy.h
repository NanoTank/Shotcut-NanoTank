/* Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include "jobs/encodejob.h"

#include <QHash>
#include <QJsonObject>

namespace StreamCopy {
QString executable(const QString &name);
QJsonObject probe(const QString &path, bool includeChapters = false);
QString tag(const QJsonObject &stream, const QString &name);
QString dispositions(const QJsonObject &stream);

class Inspection
{
public:
    Inspection(const QString &target, const QString &container,
               double fps);
    QString source(const QDomDocument &document, bool video, bool shutter, EncodeJob::Source &result,
                   QJsonObject &stream);

private:
    QString m_target;
    QString m_container;
    double m_fps;
    QHash<QString, QJsonObject> m_files;
    QHash<QString, QString> m_checkedStreams;
};
}
