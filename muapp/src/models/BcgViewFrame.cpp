#include "BcgViewFrame.h"

BcgViewFrame::BcgViewFrame(const qint64 timestamp,
                           const double heartWave,
                           const double sbp,
                           const double dbp,
                           const double heartRate)
    : m_heartWavePoint{static_cast<qreal>(timestamp), static_cast<qreal>(heartWave)}
, m_sbpPoint{static_cast<qreal>(timestamp), static_cast<qreal>(sbp)}
, m_dbpPoint{static_cast<qreal>(timestamp), static_cast<qreal>(dbp)}
, m_heartRate(heartRate)
, m_sbp(sbp)
, m_dbp(dbp)
{
}

QPointF BcgViewFrame::heartWavePoint() const {
    return m_heartWavePoint;
}

QPointF BcgViewFrame::sbpPoint() const {
    return m_sbpPoint;
}

QPointF BcgViewFrame::dbpPoint() const {
    return m_dbpPoint;
}

double BcgViewFrame::heartRate() const {
    return m_heartRate;
}

double BcgViewFrame::sbp() const {
    return m_sbp;
}

double BcgViewFrame::dbp() const {
    return m_dbp;
}