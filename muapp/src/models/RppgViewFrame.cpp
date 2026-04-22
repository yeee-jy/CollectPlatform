#include "RppgViewFrame.h"

RppgViewFrame::RppgViewFrame(const qint64 timestamp,
                             const double heartWave,
                             const double spo2,
                             const double heartRate)
    : m_heartWavePoint{static_cast<qreal>(timestamp), static_cast<qreal>(heartWave)}
    , m_spo2Point{static_cast<qreal>(timestamp), static_cast<qreal>(spo2)}
    , m_heartRate(heartRate)
    , m_spo2(spo2)
{
}

QPointF RppgViewFrame::heartWavePoint() const
{
    return m_heartWavePoint;
}

QPointF RppgViewFrame::spo2Point() const
{
    return m_spo2Point;
}

double RppgViewFrame::heartRate() const
{
    return m_heartRate;
}

double RppgViewFrame::spo2() const
{
    return m_spo2;
}

QVariantMap RppgViewFrame::toVariantMap() const
{
    QVariantMap map;
    map.insert("heartWavePoint", QVariant::fromValue(m_heartWavePoint));
    map.insert("spo2Point", QVariant::fromValue(m_spo2Point));
    map.insert("heartRate", m_heartRate);
    map.insert("spo2", m_spo2);
    return map;
}