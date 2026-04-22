#pragma once

#include <QtCore/QMetaType>
#include <QtCore/QVariantMap>
#include <QtCore/QPointF>

class RppgViewFrame
{
public:
    RppgViewFrame() = default;

    RppgViewFrame(qint64 timestamp,
                  double heartWave,
                  double spo2,
                  double heartRate);

    QPointF heartWavePoint() const;
    QPointF spo2Point() const;

    double heartRate() const;
    double spo2() const;

    QVariantMap toVariantMap() const;

private:
    QPointF m_heartWavePoint;
    QPointF m_spo2Point;

    double m_heartRate = -1.0;
    double m_spo2 = -1.0;
};

Q_DECLARE_METATYPE(RppgViewFrame)