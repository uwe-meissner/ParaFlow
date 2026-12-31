// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "sqlitedeviceidentificationservice.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QMetaObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QUuid>

#include <utility>

namespace ParaFlow {
namespace {

constexpr int CurrentSchemaVersion = 2;

QString newConnectionName()
{
    return QStringLiteral("paraflow-training-%1")
        .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
}

bool execute(QSqlDatabase &database, const QString &sql, QString &error)
{
    QSqlQuery query(database);
    if (query.exec(sql))
        return true;
    error = query.lastError().text();
    return false;
}

bool addDevice(QSqlDatabase &database,
               const QString &productCode,
               const QString &productionOrderNumber,
               const QString &materialDescription,
               const QString &typeDesignator,
               const QString &mainEsnType,
               const QString &mainEsn,
               int lastPhaseId,
               int lastPhaseStatus,
               const QList<QPair<QString, QString>> &identifiers,
               QString &error)
{
    QSqlQuery deviceQuery(database);
    deviceQuery.prepare(QStringLiteral(
        "INSERT INTO devices (product_code, production_order_number, "
        "material_description, type_designator, main_esn_type, main_esn, "
        "last_phase_id, last_phase_status) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    deviceQuery.addBindValue(productCode);
    deviceQuery.addBindValue(productionOrderNumber);
    deviceQuery.addBindValue(materialDescription);
    deviceQuery.addBindValue(typeDesignator);
    deviceQuery.addBindValue(mainEsnType);
    deviceQuery.addBindValue(mainEsn);
    deviceQuery.addBindValue(lastPhaseId);
    deviceQuery.addBindValue(lastPhaseStatus);
    if (!deviceQuery.exec()) {
        error = deviceQuery.lastError().text();
        return false;
    }

    const QVariant deviceId = deviceQuery.lastInsertId();
    QSqlQuery identifierQuery(database);
    identifierQuery.prepare(QStringLiteral(
        "INSERT INTO device_identifiers "
        "(identifier_type, identifier, device_id) VALUES (?, ?, ?)"));
    for (const auto &identifier : identifiers) {
        identifierQuery.bindValue(0, identifier.first);
        identifierQuery.bindValue(1, identifier.second);
        identifierQuery.bindValue(2, deviceId);
        if (!identifierQuery.exec()) {
            error = identifierQuery.lastError().text();
            return false;
        }
    }
    return true;
}

bool addSyntheticDevice(QSqlDatabase &database,
                       const QString &suffix,
                       int orderNumber,
                       int lastPhaseId,
                       int lastPhaseStatus,
                       bool addAliases,
                       QString &error)
{
    const QString number = QString::number(orderNumber).rightJustified(3, '0');
    const QString esn = QStringLiteral("TRAINING-ESN-%1").arg(number);
    QList<QPair<QString, QString>> identifiers{
        {QStringLiteral("PSN"),
         QStringLiteral("TRAINING-PSN-%1").arg(number)}
    };
    if (addAliases) {
        identifiers.append({QStringLiteral("PUBLIC_ID"),
                            QStringLiteral("TRAINING-PUBLIC-%1").arg(number)});
        identifiers.append({QStringLiteral("ESN"), esn});
    }

    return addDevice(
        database,
        QStringLiteral("PF-TRAINING-%1").arg(suffix),
        QStringLiteral("TRAINING-ORDER-%1").arg(number),
        QStringLiteral("Synthetic training unit %1").arg(suffix),
        QStringLiteral("PF-TRAIN-%1").arg(suffix),
        QStringLiteral("TRAINING_ESN"),
        esn,
        lastPhaseId,
        lastPhaseStatus,
        identifiers,
        error);
}

bool createVersionZeroSchema(QSqlDatabase &database, QString &error)
{
    if (!execute(
            database,
            QStringLiteral(
                "CREATE TABLE devices ("
                "device_id INTEGER PRIMARY KEY, "
                "product_code TEXT NOT NULL, "
                "production_order_number TEXT NOT NULL, "
                "material_description TEXT NOT NULL, "
                "type_designator TEXT NOT NULL, "
                "main_esn_type TEXT NOT NULL, "
                "main_esn TEXT NOT NULL, "
                "last_phase_id INTEGER NOT NULL, "
                "last_phase_status INTEGER NOT NULL)"),
            error)) {
        return false;
    }
    if (!execute(
            database,
            QStringLiteral(
                "CREATE TABLE device_identifiers ("
                "identifier_type TEXT NOT NULL, "
                "identifier TEXT NOT NULL, "
                "device_id INTEGER NOT NULL "
                "REFERENCES devices(device_id) ON DELETE CASCADE, "
                "PRIMARY KEY (identifier_type, identifier))"),
            error)) {
        return false;
    }

    return addSyntheticDevice(database, QStringLiteral("A"), 1, 440, 1, true,
                              error)
        && addSyntheticDevice(database, QStringLiteral("B"), 2, 440, 0, true,
                              error)
        && addSyntheticDevice(database, QStringLiteral("C"), 3, -1, -1, false,
                              error)
        && addSyntheticDevice(database, QStringLiteral("D"), 4, 300, 0, false,
                              error);
}

bool migrateVersionOneSchema(QSqlDatabase &database, QString &error)
{
    if (!execute(database,
                 QStringLiteral(
                     "ALTER TABLE devices ADD COLUMN last_phase_id "
                     "INTEGER NOT NULL DEFAULT -1"),
                 error)) {
        return false;
    }
    if (!execute(database,
                 QStringLiteral(
                     "ALTER TABLE devices ADD COLUMN last_phase_status "
                     "INTEGER NOT NULL DEFAULT -1"),
                 error)) {
        return false;
    }
    if (!execute(
            database,
            QStringLiteral(
                "UPDATE devices SET last_phase_id = 440, last_phase_status = 1 "
                "WHERE product_code = 'PF-TRAINING-A'"),
            error)) {
        return false;
    }
    if (!execute(
            database,
            QStringLiteral(
                "UPDATE devices SET last_phase_id = 440, last_phase_status = 0 "
                "WHERE product_code = 'PF-TRAINING-B'"),
            error)) {
        return false;
    }

    return addSyntheticDevice(database, QStringLiteral("C"), 3, -1, -1, false,
                              error)
        && addSyntheticDevice(database, QStringLiteral("D"), 4, 300, 0, false,
                              error);
}

bool findDevice(const QString &databasePath,
                const QString &identifierType,
                const QString &identifier,
                QJsonObject &deviceData,
                QString &error)
{
    const QString connectionName = newConnectionName();
    bool found = false;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(
            QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            error = database.lastError().text();
        } else {
            QSqlQuery query(database);
            query.prepare(QStringLiteral(
                "SELECT d.product_code, d.production_order_number, "
                "d.material_description, d.type_designator, d.main_esn_type, "
                "d.main_esn, d.last_phase_id, d.last_phase_status "
                "FROM device_identifiers i "
                "JOIN devices d ON d.device_id = i.device_id "
                "WHERE i.identifier_type = ? AND i.identifier = ?"));
            query.addBindValue(identifierType.trimmed().toUpper());
            query.addBindValue(identifier);
            if (!query.exec()) {
                error = query.lastError().text();
            } else if (query.next()) {
                deviceData = {
                    {QStringLiteral("identifierType"), identifierType},
                    {QStringLiteral("identifier"), identifier},
                    {QStringLiteral("productCode"), query.value(0).toString()},
                    {QStringLiteral("productionOrderNumber"),
                     query.value(1).toString()},
                    {QStringLiteral("materialDescription"),
                     query.value(2).toString()},
                    {QStringLiteral("typeDesignator"), query.value(3).toString()},
                    {QStringLiteral("mainEsnType"), query.value(4).toString()},
                    {QStringLiteral("mainEsn"), query.value(5).toString()},
                    {QStringLiteral("lastPhaseId"), query.value(6).toInt()},
                    {QStringLiteral("lastPhaseStatus"), query.value(7).toInt()}
                };
                found = true;
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(connectionName);

    if (!found && error.isEmpty())
        error = QStringLiteral("No training device matches the supplied identifier.");
    return found;
}

} // namespace

SqliteDeviceIdentificationService::SqliteDeviceIdentificationService(
    QString databasePath,
    QObject *parent)
    : DeviceIdentificationService(parent),
      m_databasePath(std::move(databasePath))
{
    m_pool.setMaxThreadCount(2);
}

SqliteDeviceIdentificationService::~SqliteDeviceIdentificationService()
{
    m_pool.waitForDone();
}

bool SqliteDeviceIdentificationService::initializeDatabase(
    const QString &databasePath,
    QString &error)
{
    if (databasePath.trimmed().isEmpty()) {
        error = QStringLiteral("Training database path is empty.");
        return false;
    }
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        error = QStringLiteral("Qt SQLite database driver is unavailable.");
        return false;
    }

    const QFileInfo databaseFile(databasePath);
    if (!QDir().mkpath(databaseFile.absolutePath())) {
        error = QStringLiteral("Cannot create training database directory: %1")
                    .arg(databaseFile.absolutePath());
        return false;
    }

    const QString connectionName = newConnectionName();
    bool initialized = false;
    {
        QSqlDatabase database = QSqlDatabase::addDatabase(
            QStringLiteral("QSQLITE"), connectionName);
        database.setDatabaseName(databasePath);
        if (!database.open()) {
            error = database.lastError().text();
        } else {
            QSqlQuery versionQuery(database);
            if (!versionQuery.exec(QStringLiteral("PRAGMA user_version"))
                || !versionQuery.next()) {
                error = versionQuery.lastError().text();
            } else {
                const int schemaVersion = versionQuery.value(0).toInt();
                if (schemaVersion > CurrentSchemaVersion) {
                    error = QStringLiteral(
                        "Training database schema version %1 is newer than supported version %2.")
                                .arg(schemaVersion)
                                .arg(CurrentSchemaVersion);
                } else if (schemaVersion == CurrentSchemaVersion) {
                    initialized = true;
                } else if (!database.transaction()) {
                    error = database.lastError().text();
                } else {
                    bool migrationOk = false;
                    if (schemaVersion == 0)
                        migrationOk = createVersionZeroSchema(database, error);
                    else if (schemaVersion == 1)
                        migrationOk = migrateVersionOneSchema(database, error);
                    if (migrationOk) {
                        migrationOk = execute(
                            database,
                            QStringLiteral("PRAGMA user_version = 2"),
                            error);
                    }
                    if (migrationOk) {
                        initialized = database.commit();
                        if (!initialized) {
                            error = database.lastError().text();
                            database.rollback();
                        }
                    } else {
                        database.rollback();
                    }
                }
            }
            database.close();
        }
    }
    QSqlDatabase::removeDatabase(connectionName);
    if (initialized)
        error.clear();
    return initialized;
}

void SqliteDeviceIdentificationService::identify(
    const QString &requestId,
    const QString &identifierType,
    const QString &identifier)
{
    if (QThread::currentThread() != thread()) {
        emit identificationFailed(
            requestId,
            QStringLiteral("SQLite service must be called on its owning thread."));
        return;
    }
    if (requestId.isEmpty() || identifierType.trimmed().isEmpty()
        || identifier.trimmed().isEmpty()) {
        emit identificationFailed(
            requestId,
            QStringLiteral("A request id, identifier type, and identifier are required."));
        return;
    }
    if (m_activeRequests.contains(requestId)) {
        emit identificationFailed(
            requestId,
            QStringLiteral("An identification request with this id is already active."));
        return;
    }

    m_activeRequests.insert(requestId);
    m_cancelledRequests.remove(requestId);
    m_pool.start([this, requestId, identifierType, identifier] {
        QJsonObject deviceData;
        QString error;
        const bool found = findDevice(m_databasePath, identifierType,
                                      identifier, deviceData, error);
        QMetaObject::invokeMethod(
            this,
            [this, requestId, found, deviceData, error] {
                if (takeCancellation(requestId))
                    return;
                if (found)
                    emit identified(requestId, deviceData);
                else
                    emit identificationFailed(requestId, error);
            },
            Qt::QueuedConnection);
    });
}

void SqliteDeviceIdentificationService::cancel(const QString &requestId)
{
    if (m_activeRequests.contains(requestId))
        m_cancelledRequests.insert(requestId);
}

bool SqliteDeviceIdentificationService::takeCancellation(
    const QString &requestId)
{
    m_activeRequests.remove(requestId);
    return m_cancelledRequests.remove(requestId) > 0;
}

} // namespace ParaFlow
