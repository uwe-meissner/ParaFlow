// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QPluginLoader>
#include <QThread>
#include <QtAlgorithms>

#include <utility>

namespace ParaFlow {

PluginRegistry::PluginRegistry(QString pluginDirectory, QObject *parent)
    : QObject(parent),
      m_pluginDirectory(std::move(pluginDirectory))
{
}

bool PluginRegistry::load(QString &error)
{
    if (QThread::currentThread() != thread()) {
        error = QStringLiteral("Plugins must be loaded on the registry thread.");
        return false;
    }
    if (m_loaded) {
        error.clear();
        return true;
    }

    const auto failLoad = [this](QPluginLoader *pendingLoader = nullptr) {
        delete pendingLoader;
        qDeleteAll(m_loaders);
        m_loaders.clear();
        m_factories.clear();
        return false;
    };

    QDir directory(m_pluginDirectory);
    if (!directory.exists()) {
        error = QStringLiteral("Plugin directory does not exist: %1")
                    .arg(m_pluginDirectory);
        return failLoad();
    }

#if defined(Q_OS_WIN)
    const QStringList filters{QStringLiteral("*.dll")};
#elif defined(Q_OS_MACOS)
    const QStringList filters{QStringLiteral("*.dylib"), QStringLiteral("*.so")};
#else
    const QStringList filters{QStringLiteral("*.so")};
#endif

    const QFileInfoList files = directory.entryInfoList(
        filters, QDir::Files, QDir::Name);
    if (files.isEmpty()) {
        error = QStringLiteral("No plugin libraries found in %1.")
                    .arg(m_pluginDirectory);
        return failLoad();
    }

    for (const QFileInfo &file : files) {
        auto *loader = new QPluginLoader(file.absoluteFilePath(), this);
        QObject *instance = loader->instance();
        if (!instance) {
            error = QStringLiteral("Cannot load plugin '%1': %2")
                        .arg(file.fileName(), loader->errorString());
            return failLoad(loader);
        }

        auto *factory = qobject_cast<WorkflowStepPlugin *>(instance);
        const QString id = loader->metaData()
                               .value(QStringLiteral("MetaData"))
                               .toObject()
                               .value(QStringLiteral("id"))
                               .toString()
                               .trimmed();
        if (!factory || id.isEmpty()) {
            error = QStringLiteral(
                        "Plugin '%1' is missing the ParaFlow step interface or metadata id.")
                        .arg(file.fileName());
            return failLoad(loader);
        }
        if (m_factories.contains(id)) {
            error = QStringLiteral("Duplicate plugin id '%1'.").arg(id);
            return failLoad(loader);
        }

        m_factories.insert(id, factory);
        m_loaders.append(loader);
    }

    m_loaded = true;
    error.clear();
    return true;
}

WorkflowStep *PluginRegistry::createStep(const QString &pluginId, QString &error)
{
    if (QThread::currentThread() != thread()) {
        error = QStringLiteral("Plugin factories must be called on the registry thread.");
        return nullptr;
    }

    WorkflowStepPlugin *factory = m_factories.value(pluginId, nullptr);
    if (!factory) {
        error = QStringLiteral("Unknown workflow plugin '%1'.").arg(pluginId);
        return nullptr;
    }

    WorkflowStep *step = factory->createStep();
    if (!step) {
        error = QStringLiteral("Plugin '%1' failed to create a step.").arg(pluginId);
        return nullptr;
    }
    if (step->parent() || step->thread() != QThread::currentThread()) {
        delete step;
        error = QStringLiteral(
                    "Plugin '%1' must return a parentless step on the registry thread.")
                    .arg(pluginId);
        return nullptr;
    }

    error.clear();
    return step;
}

QStringList PluginRegistry::pluginIds() const
{
    return m_factories.keys();
}

} // namespace ParaFlow
