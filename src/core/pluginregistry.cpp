// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "pluginregistry.h"

#include <QJsonArray>
#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QPluginLoader>
#include <QThread>
#include <QtAlgorithms>

#include <algorithm>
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
        m_descriptors.clear();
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
        const QJsonObject metadata = loader->metaData()
                                         .value(QStringLiteral("MetaData"))
                                         .toObject();
        WorkflowPluginDescriptor descriptor;
        descriptor.id = metadata.value(QStringLiteral("id")).toString().trimmed();
        descriptor.name = metadata.value(QStringLiteral("name")).toString().trimmed();
        descriptor.version = metadata.value(QStringLiteral("version")).toString().trimmed();
        const QJsonValue apiVersion = metadata.value(QStringLiteral("apiVersion"));
        const QJsonValue servicesValue = metadata.value(QStringLiteral("services"));
        bool servicesValid = servicesValue.isArray();
        if (servicesValid) {
            for (const QJsonValue &serviceValue : servicesValue.toArray()) {
                const QString service = serviceValue.toString().trimmed();
                if (!serviceValue.isString() || service.isEmpty()
                    || descriptor.requiredServices.contains(service)) {
                    servicesValid = false;
                    break;
                }
                descriptor.requiredServices.append(service);
            }
        }

        if (!factory || descriptor.id.isEmpty() || descriptor.name.isEmpty()
            || descriptor.version.isEmpty() || !apiVersion.isDouble()
            || apiVersion.toInt(-1) != 2 || !servicesValid) {
            error = QStringLiteral(
                        "Plugin '%1' has an incompatible step interface or invalid metadata.")
                        .arg(file.fileName());
            return failLoad(loader);
        }
        if (m_factories.contains(descriptor.id)) {
            error = QStringLiteral("Duplicate plugin id '%1'.").arg(descriptor.id);
            return failLoad(loader);
        }

        m_factories.insert(descriptor.id, factory);
        m_descriptors.insert(descriptor.id, descriptor);
        m_loaders.append(loader);
    }

    m_loaded = true;
    error.clear();
    return true;
}

WorkflowStep *PluginRegistry::createStep(const QString &pluginId,
                                         const WorkflowStepContext &context,
                                         QString &error)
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
    const WorkflowPluginDescriptor descriptor = m_descriptors.value(pluginId);
    for (const QString &service : descriptor.requiredServices) {
        if (!context.hasService(service)) {
            error = QStringLiteral("Plugin '%1' requires unavailable service '%2'.")
                        .arg(pluginId, service);
            return nullptr;
        }
    }

    WorkflowStep *step = factory->createStep(context);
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

QList<WorkflowPluginDescriptor> PluginRegistry::pluginDescriptors() const
{
    QList<WorkflowPluginDescriptor> descriptors = m_descriptors.values();
    std::sort(descriptors.begin(), descriptors.end(),
              [](const WorkflowPluginDescriptor &left,
                 const WorkflowPluginDescriptor &right) {
                  return left.id < right.id;
              });
    return descriptors;
}

} // namespace ParaFlow
