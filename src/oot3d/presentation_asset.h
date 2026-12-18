// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QDir>
#include <QFileInfo>
#include <QString>

namespace OOT3D::ReleaseDefaults {
// The developer launcher splits game data by region. Each player edits one
// presentation in either region, including the two map geometry files.
inline QString EditorDirectory(const QString& config_dir, bool player) {
    const auto local = QDir::cleanPath(config_dir);
    if (player) return local;
    const QDir profile(QDir::cleanPath(local + QStringLiteral("/..")));
    if (QDir(local).dirName() != QStringLiteral("config") ||
        (profile.dirName() != QStringLiteral("user-pal") &&
         profile.dirName() != QStringLiteral("user-player2-pal"))) return local;
    return profile.path().chopped(4) + QStringLiteral("/config");
}

inline QString EditorFile(const QString& config_dir, bool player) {
    return EditorDirectory(config_dir, player) + QStringLiteral("/oot3d-editor.ini");
}

// Authored geometry is a product asset, even though the editor saves it outside
// its INI. Read the embedded baseline when no local edit exists; never write to
// the user's configuration just to supply the default artwork boundaries.
inline QString PresentationAsset(const QString& local_path) {
    const QFileInfo local(local_path);
    if (local.exists()) return local_path;
    return QStringLiteral(":/oot3d/defaults/") + local.fileName();
}
}
