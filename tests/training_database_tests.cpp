// SPDX-FileCopyrightText: 2026 ParaFlow contributors
// SPDX-License-Identifier: Apache-2.0

#include "adapters/trainingdatabase/sqlitedeviceidentificationservice.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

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
