// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "adapters/trainingdatabase/sqlitedeviceidentificationservice.h"

#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

class TrainingDatabaseTests final : public QObject
{
    Q_OBJECT

private slots:
    void initializesIdempotentlyAndFindsSyntheticDevice()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath =
            directory.filePath(QStringLiteral("training.sqlite"));

        QString error;
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));

        ParaFlow::SqliteDeviceIdentificationService service(databasePath);
        QSignalSpy identified(
            &service, &ParaFlow::DeviceIdentificationService::identified);
        QVERIFY(identified.isValid());

        service.identify(QStringLiteral("request-1"),
                         QStringLiteral("PSN"),
                         QStringLiteral("TRAINING-PSN-001"));
        QTRY_COMPARE_WITH_TIMEOUT(identified.size(), 1, 5000);

        const QJsonObject result = identified.takeFirst().at(1).toJsonObject();
        QCOMPARE(result.value(QStringLiteral("identifier")).toString(),
                 QStringLiteral("TRAINING-PSN-001"));
        QCOMPARE(result.value(QStringLiteral("productCode")).toString(),
                 QStringLiteral("PF-TRAINING-A"));
        QCOMPARE(result.value(QStringLiteral("productionOrderNumber")).toString(),
                 QStringLiteral("TRAINING-ORDER-001"));
    }

    void migratesVersionOneDatabaseWithoutReplacingExistingRows()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath =
            directory.filePath(QStringLiteral("training.sqlite"));
        const QString connectionName =
            QStringLiteral("migration-test-%1")
                .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(databasePath);
            QVERIFY2(database.open(), qPrintable(database.lastError().text()));
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral(
                "CREATE TABLE devices ("
                "device_id INTEGER PRIMARY KEY, "
                "product_code TEXT NOT NULL, "
                "production_order_number TEXT NOT NULL, "
                "material_description TEXT NOT NULL, "
                "type_designator TEXT NOT NULL, "
                "main_esn_type TEXT NOT NULL, "
                "main_esn TEXT NOT NULL)")));
            QVERIFY(query.exec(QStringLiteral(
                "CREATE TABLE device_identifiers ("
                "identifier_type TEXT NOT NULL, "
                "identifier TEXT NOT NULL, "
                "device_id INTEGER NOT NULL REFERENCES devices(device_id), "
                "PRIMARY KEY (identifier_type, identifier))")));
            QVERIFY(query.exec(QStringLiteral(
                "INSERT INTO devices VALUES "
                "(1, 'PF-TRAINING-A', 'ORDER-A', 'Existing A', 'TYPE-A', "
                "'ESN', 'ESN-A'), "
                "(2, 'CUSTOM-DEVICE', 'CUSTOM-ORDER', 'Keep this row', "
                "'CUSTOM-TYPE', 'ESN', 'CUSTOM-ESN')")));
            QVERIFY(query.exec(QStringLiteral(
                "INSERT INTO device_identifiers VALUES "
                "('PSN', 'TRAINING-PSN-001', 1), "
                "('PSN', 'CUSTOM-PSN', 2)")));
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 1")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        QString error;
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));

        const QString verifyConnection =
            QStringLiteral("migration-verify-%1")
                .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), verifyConnection);
            database.setDatabaseName(databasePath);
            QVERIFY2(database.open(), qPrintable(database.lastError().text()));
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 2);

            QVERIFY(query.exec(QStringLiteral(
                "SELECT d.product_code, d.material_description, "
                "d.last_phase_id, d.last_phase_status "
                "FROM device_identifiers i "
                "JOIN devices d ON d.device_id = i.device_id "
                "WHERE i.identifier = 'CUSTOM-PSN'")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toString(), QStringLiteral("CUSTOM-DEVICE"));
            QCOMPARE(query.value(1).toString(), QStringLiteral("Keep this row"));
            QCOMPARE(query.value(2).toInt(), -1);
            QCOMPARE(query.value(3).toInt(), -1);

            QVERIFY(query.exec(QStringLiteral(
                "SELECT last_phase_id, last_phase_status FROM devices "
                "WHERE product_code = 'PF-TRAINING-A'")));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toInt(), 440);
            QCOMPARE(query.value(1).toInt(), 1);
            database.close();
        }
        QSqlDatabase::removeDatabase(verifyConnection);

        ParaFlow::SqliteDeviceIdentificationService service(databasePath);
        QSignalSpy identified(
            &service, &ParaFlow::DeviceIdentificationService::identified);
        QVERIFY(identified.isValid());
        service.identify(QStringLiteral("migrated-device"),
                         QStringLiteral("PSN"),
                         QStringLiteral("TRAINING-PSN-003"));
        QTRY_COMPARE_WITH_TIMEOUT(identified.size(), 1, 5000);
    }

    void unknownDeviceReturnsAnErrorWithoutEchoingIdentifier()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath =
            directory.filePath(QStringLiteral("training.sqlite"));
        QString error;
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));

        ParaFlow::SqliteDeviceIdentificationService service(databasePath);
        QSignalSpy failed(
            &service,
            &ParaFlow::DeviceIdentificationService::identificationFailed);
        QVERIFY(failed.isValid());

        const QString unknownIdentifier =
            QStringLiteral("NOT-A-REAL-DEVICE-ID");
        service.identify(QStringLiteral("request-unknown"),
                         QStringLiteral("PSN"),
                         unknownIdentifier);
        QTRY_COMPARE_WITH_TIMEOUT(failed.size(), 1, 5000);
        const QString message = failed.takeFirst().at(1).toString();
        QVERIFY(message.contains(QStringLiteral("No training device")));
        QVERIFY(!message.contains(unknownIdentifier));
    }

    void cancelledRequestDoesNotPublishResult()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath =
            directory.filePath(QStringLiteral("training.sqlite"));
        QString error;
        QVERIFY2(ParaFlow::SqliteDeviceIdentificationService::initializeDatabase(
                     databasePath, error),
                 qPrintable(error));

        ParaFlow::SqliteDeviceIdentificationService service(databasePath);
        QSignalSpy identified(
            &service, &ParaFlow::DeviceIdentificationService::identified);
        QSignalSpy failed(
            &service,
            &ParaFlow::DeviceIdentificationService::identificationFailed);
        QVERIFY(identified.isValid());
        QVERIFY(failed.isValid());

        service.identify(QStringLiteral("request-cancel"),
                         QStringLiteral("PSN"),
                         QStringLiteral("TRAINING-PSN-001"));
        service.cancel(QStringLiteral("request-cancel"));
        QTest::qWait(100);
        QCOMPARE(identified.size(), 0);
        QCOMPARE(failed.size(), 0);
    }
};

QTEST_GUILESS_MAIN(TrainingDatabaseTests)
#include "training_database_tests.moc"
