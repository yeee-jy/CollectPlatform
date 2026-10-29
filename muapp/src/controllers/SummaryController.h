#pragma once

#include <QObject>
#include <QPointer>
#include <QVariantList>
#include <QJsonObject>
#include <QJsonValue>
#include <QHash>
#include <QVector>
#include <QList>
#include <qqml.h>

#include <QDebug>

#include <complex>

#include "DataStreamService.h"

class SummaryController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(DataStreamService* dataStreamService
               READ dataStreamService
               WRITE setDataStreamService
               NOTIFY dataStreamServiceChanged)

    Q_PROPERTY(QVariantList physioData
               READ physioData
               NOTIFY physioDataChanged)

    Q_PROPERTY(QVariantList emotionData
               READ emotionData
               NOTIFY emotionDataChanged)

    Q_PROPERTY(QVariantList cognitionData
               READ cognitionData
               NOTIFY cognitionDataChanged)

    Q_PROPERTY(double groupSync
               READ groupSync
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(double lagSpread
               READ lagSpread
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(double participation
               READ participation
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(int validStudentCount
               READ validStudentCount
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(int minStudentsForIbiMatrix
               READ minStudentsForIbiMatrix
               WRITE setMinStudentsForIbiMatrix
               NOTIFY minStudentsForIbiMatrixChanged)

    Q_PROPERTY(QVariantList plvMatrix
               READ plvMatrix
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(QVariantList laggedPlvMatrix
               READ laggedPlvMatrix
               NOTIFY ibiMetricsChanged)

    Q_PROPERTY(QVariantList lagMatrix
               READ lagMatrix
               NOTIFY ibiMetricsChanged)

public:
    explicit SummaryController(QObject* parent = nullptr);

    DataStreamService* dataStreamService() const;
    void setDataStreamService(DataStreamService* service);

    QVariantList physioData() const;
    QVariantList emotionData() const;
    QVariantList cognitionData() const;

    double groupSync() const;
    double lagSpread() const;
    double participation() const;
    int validStudentCount() const;

    int minStudentsForIbiMatrix() const;
    void setMinStudentsForIbiMatrix(int value);

    QVariantList plvMatrix() const;
    QVariantList laggedPlvMatrix() const;
    QVariantList lagMatrix() const;

    Q_INVOKABLE void reset();

signals:
    void dataStreamServiceChanged();
    void physioDataChanged();
    void emotionDataChanged();
    void cognitionDataChanged();
    void ibiMetricsChanged();
    void minStudentsForIbiMatrixChanged();

private slots:
    void onSummaryReceived(const QJsonObject& obj);

private:
    struct IbiFrame {
        QString studentId;
        qint64 ibiWindowStartTs = 0;
        qint64 ibiWindowEndTs = 0;
        QVector<double> ibi30sMs;
        int ibiValidCount = 0;
        bool isHumanPresent = false;
        double heartRate = 0.0;
        double respiratoryRate = 0.0;
        QString fatigueState;
    };

    using Complex = std::complex<double>;

private:
    void initDefaultPhysioData();
    void initDefaultEmotionData();
    void initDefaultCognitionData();

    void resetIbiMetrics();

    int findStudentIndex(const QString& studentId) const;
    int findEmotionIndex(const QString& studentId) const;
    int findCognitionIndex(const QString& studentId) const;
    int studentSlotOf(const QString& studentId) const;

    QString studentNameOf(const QString& studentId) const;
    QString jsonValueToString(const QJsonValue& value, const QString& fallback = "-") const;

    void updateIbiFrame(const QJsonObject& obj);
    void recomputeIbiMetrics(qint64 targetRefEndTs);
    int countEligibleStudentsForRef(qint64 refEndTs) const;

    bool isFrameValidForSync(const IbiFrame& frame) const;
    bool findNearestFrameForRef(const QList<IbiFrame>& history,
                                qint64 refEndTs,
                                IbiFrame& outFrame) const;

    qint64 latestValidTsFromHistory(const QList<IbiFrame>& history) const;
    qint64 latestObservedIbiEndTs() const;

    QVector<double> parseDoubleArray(const QJsonValue& value) const;
    QVector<double> zscore(const QVector<double>& x) const;
    QVector<double> movingAverage(const QVector<double>& x, int window = 3) const;

    QVector<Complex> dft(const QVector<Complex>& x, bool inverse) const;
    QVector<double> hilbertPhase(const QVector<double>& x) const;
    QVector<double> circularMeanPhase(const QVector<QVector<double>>& phases) const;
    QVector<double> shiftWithNaN(const QVector<double>& x, int lag) const;
    double plvBetween(const QVector<double>& a, const QVector<double>& b) const;

    double pearsonCorr(const QVector<double>& a, const QVector<double>& b) const;
    double computeGroupSync(const QList<IbiFrame>& frames) const;
    double computeLagSpread(const QList<IbiFrame>& frames, int maxLag = 2) const;
    int findBestLag(const QVector<double>& ref, const QVector<double>& target, int maxLag) const;

    QVector<QVector<double>> computePlvMatrix(const QList<IbiFrame>& frames) const;
    QVector<QVector<double>> computeLaggedPlvMatrix(
        const QList<IbiFrame>& frames,
        QVector<QVector<int>>& lagMatrix,
        int maxLag) const;

private:
    QPointer<DataStreamService> m_dataStreamService;
    QVariantList m_physioData;
    QVariantList m_emotionData;
    QVariantList m_cognitionData;

    QVariantList m_plvMatrix;
    QVariantList m_laggedPlvMatrix;
    QVariantList m_lagMatrix;

    // 每个学生保存最近一段 IBI 历史窗口
    QHash<QString, QList<IbiFrame>> m_ibiFrameHistory;

    double m_groupSync = 0.0;
    double m_lagSpread = 0.0;
    double m_participation = 0.0;
    int m_validStudentCount = 0;

    // 只有当有效人数达到该阈值时，才触发任何 IBI 指标计算
    int m_minStudentsForIbiMatrix = 2;
};