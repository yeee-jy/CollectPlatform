#pragma once

#include <QtCore/QMetaType>
#include <QtCore/QObject>
#include <QtCore/QPointF>

class BcgViewFrame
{
    Q_GADGET

    Q_PROPERTY(QPointF heartWavePoint READ heartWavePoint)
    Q_PROPERTY(QPointF sbpPoint READ sbpPoint)
    Q_PROPERTY(QPointF dbpPoint READ dbpPoint)
    Q_PROPERTY(double heartRate READ heartRate)
    Q_PROPERTY(double sbp READ sbp)
    Q_PROPERTY(double dbp READ dbp)

public:
    BcgViewFrame() = default;

    BcgViewFrame(qint64 timestamp,
                 double heartWave,
                 double sbp,
                 double dbp,
                 double heartRate);

    QPointF heartWavePoint() const;
    QPointF sbpPoint() const;
    QPointF dbpPoint() const;

    double heartRate() const;
    double sbp() const;
    double dbp() const;

private:
    QPointF m_heartWavePoint;
    QPointF m_sbpPoint;
    QPointF m_dbpPoint;

    double m_heartRate = -1.0;
    double m_sbp = -1.0;
    double m_dbp = -1.0;
};

Q_DECLARE_METATYPE(BcgViewFrame)