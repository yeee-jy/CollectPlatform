#include "SummaryController.h"
#include <QDateTime>

namespace {
constexpr int kTotalStudents = 8;
constexpr int kMinIbiValidCount = 8;

// 最新文档方案：按 ibi_window_end_timestamp 对齐，默认容忍 ±500 ms
constexpr qint64 kIbiAlignToleranceMs = 500;

// 课堂版最终方案：默认时滞搜索范围 ±2 秒
constexpr int kDefaultLag = 2;
constexpr int kMaxPairwiseLag = 2;

// 每个学生保留最近 3 分钟的 IBI 历史窗口
constexpr qint64 kIbiHistoryKeepMs = 3 * 60 * 1000;

constexpr double kPi = 3.14159265358979323846;

QVariantList toVariantDoubleMatrix(const QVector<QVector<double>>& matrix)
{
    QVariantList rows;
    rows.reserve(matrix.size());

    for (const auto& row : matrix) {
        QVariantList cols;
        cols.reserve(row.size());
        for (double v : row) {
            cols.append(v);
        }
        rows.append(cols);
    }

    return rows;
}

QVariantList toVariantIntMatrix(const QVector<QVector<int>>& matrix)
{
    QVariantList rows;
    rows.reserve(matrix.size());

    for (const auto& row : matrix) {
        QVariantList cols;
        cols.reserve(row.size());
        for (int v : row) {
            cols.append(v);
        }
        rows.append(cols);
    }

    return rows;
}

QVector<QVector<double>> makeDoubleMatrix(int rows, int cols, double value = 0.0)
{
    return QVector<QVector<double>>(rows, QVector<double>(cols, value));
}

QVector<QVector<int>> makeIntMatrix(int rows, int cols, int value = 0)
{
    return QVector<QVector<int>>(rows, QVector<int>(cols, value));
}

} // namespace

// 把“绝对时间戳(Unix ms)”转成 时:分:秒
inline QString epochMsToHmsText(qint64 ms)
{
    if (ms <= 0) {
        return "-";
    }
    return QDateTime::fromMSecsSinceEpoch(ms).toLocalTime().toString("HH:mm:ss");
}

// 把“时长毫秒”转成 时:分:秒（四舍五入到秒）
inline QString durationMsToHmsText(qint64 ms)
{
    qint64 totalSeconds = (qAbs(ms) + 500) / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;

    return QString("%1:%2:%3")
        .arg(hours, 2, 10, QChar('0'))
        .arg(minutes, 2, 10, QChar('0'))
        .arg(seconds, 2, 10, QChar('0'));
}

SummaryController::SummaryController(QObject* parent)
    : QObject(parent)
{
    initDefaultPhysioData();
    initDefaultEmotionData();
    initDefaultCognitionData();

    m_plvMatrix = toVariantDoubleMatrix(makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0));
    m_laggedPlvMatrix = toVariantDoubleMatrix(makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0));
    m_lagMatrix = toVariantIntMatrix(makeIntMatrix(kTotalStudents, kTotalStudents, 0));
}

DataStreamService* SummaryController::dataStreamService() const
{
    return m_dataStreamService;
}

void SummaryController::setDataStreamService(DataStreamService* service)
{
    if (m_dataStreamService == service) {
        return;
    }

    if (m_dataStreamService) {
        disconnect(m_dataStreamService, nullptr, this, nullptr);
    }

    m_dataStreamService = service;

    if (m_dataStreamService) {
        connect(m_dataStreamService, &DataStreamService::summaryReceived,
                this, &SummaryController::onSummaryReceived);
    }

    emit dataStreamServiceChanged();
}

QVariantList SummaryController::physioData() const
{
    return m_physioData;
}

QVariantList SummaryController::emotionData() const
{
    return m_emotionData;
}

QVariantList SummaryController::cognitionData() const
{
    return m_cognitionData;
}

double SummaryController::groupSync() const
{
    return m_groupSync;
}

double SummaryController::lagSpread() const
{
    return m_lagSpread;
}

double SummaryController::participation() const
{
    return m_participation;
}

int SummaryController::validStudentCount() const
{
    return m_validStudentCount;
}

int SummaryController::minStudentsForIbiMatrix() const
{
    return m_minStudentsForIbiMatrix;
}

void SummaryController::setMinStudentsForIbiMatrix(int value)
{
    if (value < 1) {
        value = 1;
    }
    if (value > kTotalStudents) {
        value = kTotalStudents;
    }

    if (m_minStudentsForIbiMatrix == value) {
        return;
    }

    m_minStudentsForIbiMatrix = value;
    emit minStudentsForIbiMatrixChanged();

    // 阈值变化后，立即按当前历史数据重新计算一次
    recomputeIbiMetrics(latestObservedIbiEndTs());
}

QVariantList SummaryController::plvMatrix() const
{
    return m_plvMatrix;
}

QVariantList SummaryController::laggedPlvMatrix() const
{
    return m_laggedPlvMatrix;
}

QVariantList SummaryController::lagMatrix() const
{
    return m_lagMatrix;
}

void SummaryController::reset()
{
    initDefaultPhysioData();
    initDefaultEmotionData();
    initDefaultCognitionData();

    m_ibiFrameHistory.clear();

    m_groupSync = 0.0;
    m_lagSpread = 0.0;
    m_participation = 0.0;
    m_validStudentCount = 0;

    m_plvMatrix = toVariantDoubleMatrix(makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0));
    m_laggedPlvMatrix = toVariantDoubleMatrix(makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0));
    m_lagMatrix = toVariantIntMatrix(makeIntMatrix(kTotalStudents, kTotalStudents, 0));

    emit physioDataChanged();
    emit emotionDataChanged();
    emit cognitionDataChanged();
    emit ibiMetricsChanged();

    qDebug() << "SummaryController reset done.";
}

void SummaryController::initDefaultPhysioData()
{
    m_physioData.clear();

    for (int i = 1; i <= kTotalStudents; ++i) {
        m_physioData.append(QVariantMap{
            {"studentId", QString("1000%1").arg(i)},
            {"name", QString("Student %1").arg(i)},
            {"respiration", "0"},
            {"heartRate", "0"},
            {"sbp", "0"},
            {"dbp", "0"},
            {"systolic", "0"},
            {"diastolic", "0"}
        });
    }
}

void SummaryController::initDefaultEmotionData()
{
    m_emotionData.clear();

    for (int i = 1; i <= kTotalStudents; ++i) {
        m_emotionData.append(QVariantMap{
            {"studentId", QString("1000%1").arg(i)},
            {"name", QString("Student %1").arg(i)},
            {"result", "-"}
        });
    }
}

void SummaryController::initDefaultCognitionData()
{
    m_cognitionData.clear();

    for (int i = 1; i <= kTotalStudents; ++i) {
        m_cognitionData.append(QVariantMap{
            {"studentId", QString("1000%1").arg(i)},
            {"name", QString("Student %1").arg(i)},
            {"stress", "-"},
            {"fatigue", "-"}
        });
    }
}

int SummaryController::findStudentIndex(const QString& studentId) const
{
    for (int i = 0; i < m_physioData.size(); ++i) {
        const QVariantMap row = m_physioData[i].toMap();
        if (row.value("studentId").toString() == studentId) {
            return i;
        }
    }
    return -1;
}

int SummaryController::findEmotionIndex(const QString& studentId) const
{
    for (int i = 0; i < m_emotionData.size(); ++i) {
        const QVariantMap row = m_emotionData[i].toMap();
        if (row.value("studentId").toString() == studentId) {
            return i;
        }
    }
    return -1;
}

int SummaryController::findCognitionIndex(const QString& studentId) const
{
    for (int i = 0; i < m_cognitionData.size(); ++i) {
        const QVariantMap row = m_cognitionData[i].toMap();
        if (row.value("studentId").toString() == studentId) {
            return i;
        }
    }
    return -1;
}

int SummaryController::studentSlotOf(const QString& studentId) const
{
    if (studentId == "10001") return 0;
    if (studentId == "10002") return 1;
    if (studentId == "10003") return 2;
    if (studentId == "10004") return 3;
    if (studentId == "10005") return 4;
    if (studentId == "10006") return 5;
    if (studentId == "10007") return 6;
    if (studentId == "10008") return 7;
    return -1;
}

QString SummaryController::studentNameOf(const QString& studentId) const
{
    if (studentId == "10001") return "Student 1";
    if (studentId == "10002") return "Student 2";
    if (studentId == "10003") return "Student 3";
    if (studentId == "10004") return "Student 4";
    if (studentId == "10005") return "Student 5";
    if (studentId == "10006") return "Student 6";
    if (studentId == "10007") return "Student 7";
    if (studentId == "10008") return "Student 8";
    return studentId;
}

QString SummaryController::jsonValueToString(const QJsonValue& value, const QString& fallback) const
{
    if (value.isUndefined() || value.isNull()) {
        return fallback;
    }

    const QString text = value.toVariant().toString();
    return text.isEmpty() ? fallback : text;
}

QVector<double> SummaryController::parseDoubleArray(const QJsonValue& value) const
{
    QVector<double> result;

    if (!value.isArray()) {
        return result;
    }

    const QJsonArray arr = value.toArray();
    result.reserve(arr.size());

    for (const auto& v : arr) {
        result.push_back(v.toDouble());
    }

    return result;
}

QVector<double> SummaryController::zscore(const QVector<double>& x) const
{
    QVector<double> out = x;
    if (out.isEmpty()) {
        return out;
    }

    double sum = 0.0;
    for (double v : out) {
        sum += v;
    }
    const double mean = sum / static_cast<double>(out.size());

    double sq = 0.0;
    for (double v : out) {
        const double d = v - mean;
        sq += d * d;
    }

    const double std = qSqrt(sq / static_cast<double>(out.size()));
    if (std < 1e-8) {
        for (double& v : out) {
            v = 0.0;
        }
        return out;
    }

    for (double& v : out) {
        v = (v - mean) / std;
    }
    return out;
}

QVector<double> SummaryController::movingAverage(const QVector<double>& x, int window) const
{
    if (x.isEmpty() || window <= 1) {
        return x;
    }

    QVector<double> out(x.size(), 0.0);
    const int half = window / 2;

    for (int i = 0; i < x.size(); ++i) {
        int cnt = 0;
        double sum = 0.0;
        for (int j = i - half; j <= i + half; ++j) {
            if (j >= 0 && j < x.size()) {
                sum += x[j];
                ++cnt;
            }
        }
        out[i] = (cnt > 0) ? (sum / static_cast<double>(cnt)) : x[i];
    }

    return out;
}

QVector<SummaryController::Complex> SummaryController::dft(
    const QVector<Complex>& x, bool inverse) const
{
    const int n = x.size();
    QVector<Complex> out(n, Complex(0.0, 0.0));
    if (n == 0) {
        return out;
    }

    const double sign = inverse ? 1.0 : -1.0;

    for (int k = 0; k < n; ++k) {
        Complex sum(0.0, 0.0);
        for (int t = 0; t < n; ++t) {
            const double angle = sign * 2.0 * kPi * static_cast<double>(k * t) / static_cast<double>(n);
            sum += x[t] * Complex(std::cos(angle), std::sin(angle));
        }
        if (inverse) {
            sum /= static_cast<double>(n);
        }
        out[k] = sum;
    }

    return out;
}

QVector<double> SummaryController::hilbertPhase(const QVector<double>& x) const
{
    const int n = x.size();
    QVector<double> phase(n, 0.0);
    if (n == 0) {
        return phase;
    }

    QVector<Complex> input(n);
    for (int i = 0; i < n; ++i) {
        input[i] = Complex(x[i], 0.0);
    }

    QVector<Complex> X = dft(input, false);
    QVector<Complex> H(n, Complex(0.0, 0.0));

    if (n % 2 == 0) {
        H[0] = Complex(1.0, 0.0);
        H[n / 2] = Complex(1.0, 0.0);
        for (int k = 1; k < n / 2; ++k) {
            H[k] = Complex(2.0, 0.0);
        }
    } else {
        H[0] = Complex(1.0, 0.0);
        for (int k = 1; k <= (n - 1) / 2; ++k) {
            H[k] = Complex(2.0, 0.0);
        }
    }

    for (int k = 0; k < n; ++k) {
        X[k] *= H[k];
    }

    const QVector<Complex> analytic = dft(X, true);
    for (int i = 0; i < n; ++i) {
        phase[i] = std::atan2(analytic[i].imag(), analytic[i].real());
    }

    return phase;
}

QVector<double> SummaryController::circularMeanPhase(
    const QVector<QVector<double>>& phases) const
{
    if (phases.isEmpty()) {
        return {};
    }

    const int len = phases.first().size();
    QVector<double> ref(len, std::numeric_limits<double>::quiet_NaN());

    for (int t = 0; t < len; ++t) {
        Complex acc(0.0, 0.0);
        int cnt = 0;

        for (const auto& p : phases) {
            if (t >= p.size() || !std::isfinite(p[t])) {
                continue;
            }
            acc += std::polar(1.0, p[t]);
            ++cnt;
        }

        if (cnt > 0) {
            ref[t] = std::arg(acc / static_cast<double>(cnt));
        }
    }

    return ref;
}

QVector<double> SummaryController::shiftWithNaN(const QVector<double>& x, int lag) const
{
    const double nan = std::numeric_limits<double>::quiet_NaN();
    QVector<double> out(x.size(), nan);

    if (lag == 0) {
        return x;
    }

    if (lag > 0) {
        for (int i = 0; i + lag < x.size(); ++i) {
            out[i] = x[i + lag];
        }
    } else {
        const int offset = -lag;
        for (int i = offset; i < x.size(); ++i) {
            out[i] = x[i - offset];
        }
    }

    return out;
}

double SummaryController::plvBetween(const QVector<double>& a, const QVector<double>& b) const
{
    const int n = qMin(a.size(), b.size());
    if (n < 3) {
        return 0.0;
    }

    Complex acc(0.0, 0.0);
    int cnt = 0;

    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(a[i]) || !std::isfinite(b[i])) {
            continue;
        }

        const double delta = a[i] - b[i];
        acc += std::polar(1.0, delta);
        ++cnt;
    }

    if (cnt < 3) {
        return 0.0;
    }

    return std::abs(acc / static_cast<double>(cnt));
}

double SummaryController::pearsonCorr(const QVector<double>& a, const QVector<double>& b) const
{
    const int n = qMin(a.size(), b.size());
    if (n < 3) {
        return 0.0;
    }

    double meanA = 0.0;
    double meanB = 0.0;
    for (int i = 0; i < n; ++i) {
        meanA += a[i];
        meanB += b[i];
    }
    meanA /= static_cast<double>(n);
    meanB /= static_cast<double>(n);

    double num = 0.0;
    double denA = 0.0;
    double denB = 0.0;

    for (int i = 0; i < n; ++i) {
        const double da = a[i] - meanA;
        const double db = b[i] - meanB;
        num += da * db;
        denA += da * da;
        denB += db * db;
    }

    if (denA < 1e-12 || denB < 1e-12) {
        return 0.0;
    }

    return num / qSqrt(denA * denB);
}

int SummaryController::findBestLag(const QVector<double>& ref,
                                   const QVector<double>& target,
                                   int maxLag) const
{
    int bestLag = 0;
    double bestScore = -1.0;

    for (int lag = -maxLag; lag <= maxLag; ++lag) {
        const QVector<double> shifted = shiftWithNaN(target, lag);
        const double score = plvBetween(shifted, ref);

        if (score > bestScore) {
            bestScore = score;
            bestLag = lag;
        }
    }

    return bestLag;
}

double SummaryController::computeGroupSync(const QList<IbiFrame>& frames) const
{
    if (frames.size() < 2) {
        return 0.0;
    }

    QVector<QVector<double>> phases;
    phases.reserve(frames.size());

    for (const auto& frame : frames) {
        QVector<double> x = zscore(frame.ibi30sMs);
        x = movingAverage(x, 3);
        phases.push_back(hilbertPhase(x));
    }

    if (phases.isEmpty() || phases.first().size() < 3) {
        return 0.0;
    }

    const QVector<double> phaseRef = circularMeanPhase(phases);

    QVector<QVector<double>> alignedPhases;
    alignedPhases.reserve(phases.size());

    for (const auto& phase : phases) {
        const int bestLag = findBestLag(phaseRef, phase, kDefaultLag);
        alignedPhases.push_back(shiftWithNaN(phase, bestLag));
    }

    const int len = phaseRef.size();
    double sumOrder = 0.0;
    int validCols = 0;

    for (int t = 0; t < len; ++t) {
        Complex acc(0.0, 0.0);
        int cnt = 0;
        bool allValid = true;

        for (const auto& phase : alignedPhases) {
            if (t >= phase.size() || !std::isfinite(phase[t])) {
                allValid = false;
                break;
            }
            acc += std::polar(1.0, phase[t]);
            ++cnt;
        }

        if (!allValid || cnt < 2) {
            continue;
        }

        sumOrder += std::abs(acc / static_cast<double>(cnt));
        ++validCols;
    }

    if (validCols < 3) {
        return 0.0;
    }

    return sumOrder / static_cast<double>(validCols);
}

double SummaryController::computeLagSpread(const QList<IbiFrame>& frames, int maxLag) const
{
    if (frames.size() < 2) {
        return 0.0;
    }

    QVector<QVector<double>> phases;
    phases.reserve(frames.size());

    for (const auto& frame : frames) {
        QVector<double> x = zscore(frame.ibi30sMs);
        x = movingAverage(x, 3);
        phases.push_back(hilbertPhase(x));
    }

    if (phases.isEmpty() || phases.first().size() < 3) {
        return 0.0;
    }

    const QVector<double> phaseRef = circularMeanPhase(phases);

    QVector<int> lags;
    lags.reserve(phases.size());

    for (const auto& phase : phases) {
        lags.push_back(findBestLag(phaseRef, phase, maxLag));
    }

    double mean = 0.0;
    for (int lag : lags) {
        mean += static_cast<double>(lag);
    }
    mean /= static_cast<double>(lags.size());

    double sq = 0.0;
    for (int lag : lags) {
        const double d = static_cast<double>(lag) - mean;
        sq += d * d;
    }

    return qSqrt(sq / static_cast<double>(lags.size()));
}

QVector<QVector<double>> SummaryController::computePlvMatrix(const QList<IbiFrame>& frames) const
{
    const int n = frames.size();
    QVector<QVector<double>> mat = makeDoubleMatrix(n, n, 0.0);

    if (n == 0) {
        return mat;
    }

    QVector<QVector<double>> phases;
    phases.reserve(n);

    for (const auto& frame : frames) {
        QVector<double> x = zscore(frame.ibi30sMs);
        x = movingAverage(x, 3);
        phases.push_back(hilbertPhase(x));
    }

    for (int i = 0; i < n; ++i) {
        mat[i][i] = 1.0;
        for (int j = i + 1; j < n; ++j) {
            double plv = plvBetween(phases[i], phases[j]);
            if (!std::isfinite(plv)) {
                plv = 0.0;
            }
            mat[i][j] = plv;
            mat[j][i] = plv;
        }
    }

    return mat;
}

QVector<QVector<double>> SummaryController::computeLaggedPlvMatrix(
    const QList<IbiFrame>& frames,
    QVector<QVector<int>>& lagMatrix,
    int maxLag) const
{
    const int n = frames.size();
    QVector<QVector<double>> mat = makeDoubleMatrix(n, n, 0.0);
    lagMatrix = makeIntMatrix(n, n, 0);

    if (n == 0) {
        return mat;
    }

    QVector<QVector<double>> phases;
    phases.reserve(n);

    for (const auto& frame : frames) {
        QVector<double> x = zscore(frame.ibi30sMs);
        x = movingAverage(x, 3);
        phases.push_back(hilbertPhase(x));
    }

    for (int i = 0; i < n; ++i) {
        mat[i][i] = 1.0;
        lagMatrix[i][i] = 0;

        for (int j = i + 1; j < n; ++j) {
            double bestScore = -1.0;
            int bestLag = 0;

            for (int lag = -maxLag; lag <= maxLag; ++lag) {
                const QVector<double> shifted = shiftWithNaN(phases[j], lag);
                const double score = plvBetween(phases[i], shifted);
                if (score > bestScore) {
                    bestScore = score;
                    bestLag = lag;
                }
            }

            if (!std::isfinite(bestScore) || bestScore < 0.0) {
                bestScore = 0.0;
                bestLag = 0;
            }

            mat[i][j] = bestScore;
            mat[j][i] = bestScore;

            lagMatrix[i][j] = bestLag;
            lagMatrix[j][i] = -bestLag;
        }
    }

    return mat;
}

bool SummaryController::isFrameValidForSync(const IbiFrame& frame) const
{
    return frame.isHumanPresent &&
           frame.ibiValidCount >= kMinIbiValidCount &&
           frame.ibi30sMs.size() == 30 &&
           frame.ibiWindowEndTs > 0;
}

bool SummaryController::findNearestFrameForRef(
    const QList<IbiFrame>& history,
    qint64 refEndTs,
    IbiFrame& outFrame) const
{
    bool found = false;
    qint64 bestRawDiffMs = std::numeric_limits<qint64>::max();

    for (const auto& frame : history) {
        if (!isFrameValidForSync(frame)) {
            continue;
        }

        const qint64 rawDiffMs = qAbs(frame.ibiWindowEndTs - refEndTs);
        if (rawDiffMs > kIbiAlignToleranceMs) {
            continue;
        }

        if (!found || rawDiffMs < bestRawDiffMs) {
            bestRawDiffMs = rawDiffMs;
            outFrame = frame;
            found = true;
        }
    }

    return found;
}

qint64 SummaryController::latestValidTsFromHistory(const QList<IbiFrame>& history) const
{
    for (int i = history.size() - 1; i >= 0; --i) {
        if (isFrameValidForSync(history[i])) {
            return history[i].ibiWindowEndTs;
        }
    }
    return -1;
}

qint64 SummaryController::latestObservedIbiEndTs() const
{
    qint64 latestTs = -1;

    for (auto it = m_ibiFrameHistory.constBegin(); it != m_ibiFrameHistory.constEnd(); ++it) {
        const qint64 latestValidTs = latestValidTsFromHistory(it.value());
        if (latestValidTs > 0) {
            latestTs = qMax(latestTs, latestValidTs);
        }
    }

    return latestTs;
}

void SummaryController::updateIbiFrame(const QJsonObject& obj)
{
    const QString studentId = obj.value("student_id").toString();
    if (studentId.isEmpty()) {
        return;
    }

    IbiFrame frame;
    frame.studentId = studentId;
    frame.ibiWindowStartTs = static_cast<qint64>(obj.value("ibi_window_start_timestamp").toDouble());
    frame.ibiWindowEndTs = static_cast<qint64>(obj.value("ibi_window_end_timestamp").toDouble());
    frame.ibi30sMs = parseDoubleArray(obj.value("ibi_30s_ms"));
    frame.ibiValidCount = obj.value("ibi_valid_count").toInt(0);
    frame.isHumanPresent = obj.value("is_human_present").toBool(false);
    frame.heartRate = obj.value("heart_rate").toDouble();
    frame.respiratoryRate = obj.value("respiratory_rate").toDouble();
    frame.fatigueState = obj.value("fatigue_state").toString();

    auto& history = m_ibiFrameHistory[studentId];

    bool replaced = false;
    for (auto& oldFrame : history) {
        if (oldFrame.ibiWindowEndTs == frame.ibiWindowEndTs) {
            oldFrame = frame;
            replaced = true;
            break;
        }
    }

    if (!replaced) {
        history.push_back(frame);
    }

    std::sort(history.begin(), history.end(),
              [](const IbiFrame& a, const IbiFrame& b) {
                  return a.ibiWindowEndTs < b.ibiWindowEndTs;
              });

    const qint64 newestTs = history.isEmpty() ? 0 : history.back().ibiWindowEndTs;
    while (!history.isEmpty() &&
           history.front().ibiWindowEndTs < newestTs - kIbiHistoryKeepMs) {
        history.removeFirst();
    }
}

void SummaryController::recomputeIbiMetrics(qint64 targetRefEndTs)
{
    QVector<QVector<double>> densePlv = makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0);
    QVector<QVector<double>> denseLaggedPlv = makeDoubleMatrix(kTotalStudents, kTotalStudents, 0.0);
    QVector<QVector<int>> denseLag = makeIntMatrix(kTotalStudents, kTotalStudents, 0);

    if (targetRefEndTs <= 0) {
        m_validStudentCount = 0;
        m_participation = 0.0;
        m_groupSync = 0.0;
        m_lagSpread = 0.0;
        m_plvMatrix = toVariantDoubleMatrix(densePlv);
        m_laggedPlvMatrix = toVariantDoubleMatrix(denseLaggedPlv);
        m_lagMatrix = toVariantIntMatrix(denseLag);
        emit ibiMetricsChanged();
        qDebug() << "[IBI] invalid target batch";
        return;
    }

    QList<IbiFrame> valid;

    qDebug() << "================ IBI BATCH DEBUG ================";
    qDebug() << "[IBI BATCH]"
             << "targetRefTime =" << epochMsToHmsText(targetRefEndTs)
             << "tolerance =" << durationMsToHmsText(kIbiAlignToleranceMs)
             << "globalLatestTime =" << epochMsToHmsText(latestObservedIbiEndTs());

    for (auto it = m_ibiFrameHistory.constBegin(); it != m_ibiFrameHistory.constEnd(); ++it) {
        const QString studentId = it.key();
        const QList<IbiFrame>& history = it.value();

        IbiFrame picked;
        if (findNearestFrameForRef(history, targetRefEndTs, picked)) {
            valid.push_back(picked);

            qDebug() << "[IBI PICK]"
                     << "student =" << studentId
                     << "pickedEndTime =" << epochMsToHmsText(picked.ibiWindowEndTs)
                     << "pickedStartTime =" << epochMsToHmsText(picked.ibiWindowStartTs)
                     << "refEndTime =" << epochMsToHmsText(targetRefEndTs)
                     << "diff =" << durationMsToHmsText(qAbs(picked.ibiWindowEndTs - targetRefEndTs))
                     << "ibiValidCount =" << picked.ibiValidCount
                     << "isHumanPresent =" << picked.isHumanPresent
                     << "ibiSize =" << picked.ibi30sMs.size();
        } else {
            const qint64 latestValidTs = latestValidTsFromHistory(history);
            if (latestValidTs > 0) {
                qDebug() << "[IBI PICK MISS]"
                         << "student =" << studentId
                         << "latestValidTime =" << epochMsToHmsText(latestValidTs)
                         << "refEndTime =" << epochMsToHmsText(targetRefEndTs)
                         << "diffToRef =" << durationMsToHmsText(qAbs(latestValidTs - targetRefEndTs))
                         << "reason = no_frame_within_tolerance";
            } else {
                qDebug() << "[IBI PICK MISS]"
                         << "student =" << studentId
                         << "reason = no_valid_frame";
            }
        }
    }

    m_validStudentCount = valid.size();
    m_participation = static_cast<double>(m_validStudentCount) / static_cast<double>(kTotalStudents);

    if (m_validStudentCount < 2) {
        m_groupSync = 0.0;
        m_lagSpread = 0.0;
        m_plvMatrix = toVariantDoubleMatrix(densePlv);
        m_laggedPlvMatrix = toVariantDoubleMatrix(denseLaggedPlv);
        m_lagMatrix = toVariantIntMatrix(denseLag);

        emit ibiMetricsChanged();

        qDebug() << "[IBI RESULT]"
                 << "valid =" << m_validStudentCount
                 << "participation =" << m_participation
                 << "groupSync =" << m_groupSync
                 << "lagSpread =" << m_lagSpread
                 << "refEndTime =" << epochMsToHmsText(targetRefEndTs);
        qDebug() << "=================================================";
        return;
    }

    // 标量指标保持原逻辑：只要有效人数 >= 2 就计算
    m_groupSync = computeGroupSync(valid);
    m_lagSpread = computeLagSpread(valid, kDefaultLag);

    // 只有当有效人数达到阈值时，才计算 IBI 的几个矩阵
    if (m_validStudentCount < m_minStudentsForIbiMatrix) {
        m_plvMatrix = toVariantDoubleMatrix(densePlv);
        m_laggedPlvMatrix = toVariantDoubleMatrix(denseLaggedPlv);
        m_lagMatrix = toVariantIntMatrix(denseLag);

        emit ibiMetricsChanged();

        qDebug() << "[IBI RESULT]"
                 << "valid =" << m_validStudentCount
                 << "participation =" << m_participation
                 << "groupSync =" << m_groupSync
                 << "lagSpread =" << m_lagSpread
                 << "matrixSkipped = true"
                 << "minStudentsForIbiMatrix =" << m_minStudentsForIbiMatrix
                 << "refEndTime =" << epochMsToHmsText(targetRefEndTs);
        qDebug() << "=================================================";
        return;
    }

    const QVector<QVector<double>> smallPlv = computePlvMatrix(valid);

    QVector<QVector<int>> smallLagMatrix;
    const QVector<QVector<double>> smallLaggedPlv = computeLaggedPlvMatrix(
        valid, smallLagMatrix, kMaxPairwiseLag);

    QVector<int> studentSlots;
    studentSlots.reserve(valid.size());
    for (const auto& frame : valid) {
        studentSlots.push_back(studentSlotOf(frame.studentId));
    }

    for (int i = 0; i < valid.size(); ++i) {
        if (studentSlots[i] < 0) {
            continue;
        }

        densePlv[studentSlots[i]][studentSlots[i]] = 1.0;
        denseLaggedPlv[studentSlots[i]][studentSlots[i]] = 1.0;
        denseLag[studentSlots[i]][studentSlots[i]] = 0;

        for (int j = i + 1; j < valid.size(); ++j) {
            if (studentSlots[j] < 0) {
                continue;
            }

            densePlv[studentSlots[i]][studentSlots[j]] = smallPlv[i][j];
            densePlv[studentSlots[j]][studentSlots[i]] = smallPlv[j][i];

            denseLaggedPlv[studentSlots[i]][studentSlots[j]] = smallLaggedPlv[i][j];
            denseLaggedPlv[studentSlots[j]][studentSlots[i]] = smallLaggedPlv[j][i];

            denseLag[studentSlots[i]][studentSlots[j]] = smallLagMatrix[i][j];
            denseLag[studentSlots[j]][studentSlots[i]] = smallLagMatrix[j][i];
        }
    }

    m_plvMatrix = toVariantDoubleMatrix(densePlv);
    m_laggedPlvMatrix = toVariantDoubleMatrix(denseLaggedPlv);
    m_lagMatrix = toVariantIntMatrix(denseLag);

    emit ibiMetricsChanged();

    qDebug() << "[IBI RESULT]"
             << "valid =" << m_validStudentCount
             << "participation =" << m_participation
             << "groupSync =" << m_groupSync
             << "lagSpread =" << m_lagSpread
             << "refEndTime =" << epochMsToHmsText(targetRefEndTs);
    qDebug() << "=================================================";
}

void SummaryController::onSummaryReceived(const QJsonObject& obj)
{
    const QString studentId = obj.value("student_id").toString();
    if (studentId.isEmpty()) {
        qWarning() << "SummaryController: student_id is empty";
        return;
    }

    const QString dataType = obj.value("data_type").toString();
    const bool isMmwave = (dataType == "mmwave" || dataType == "mmwav");

    // 1. 生理数据
    if (isMmwave ||
        dataType == "bcg" ||
        obj.contains("respiratory_rate") ||
        obj.contains("heart_rate") ||
        obj.contains("sbp") ||
        obj.contains("dbp") ||
        obj.contains("systolic") ||
        obj.contains("diastolic"))
    {
        int idx = findStudentIndex(studentId);

        QVariantMap physioRow;
        if (idx >= 0) {
            physioRow = m_physioData[idx].toMap();
        } else {
            physioRow["studentId"] = studentId;
            physioRow["name"] = studentNameOf(studentId);
            physioRow["respiration"] = "0";
            physioRow["heartRate"] = "0";
            physioRow["sbp"] = "0";
            physioRow["dbp"] = "0";
            physioRow["systolic"] = "0";
            physioRow["diastolic"] = "0";
        }

        if (obj.contains("respiratory_rate")) {
            physioRow["respiration"] = jsonValueToString(
                obj.value("respiratory_rate"),
                physioRow.value("respiration").toString()
            );
        }

        if (obj.contains("heart_rate")) {
            physioRow["heartRate"] = jsonValueToString(
                obj.value("heart_rate"),
                physioRow.value("heartRate").toString()
            );
        }

        if (obj.contains("sbp")) {
            const QString sbp = jsonValueToString(
                obj.value("sbp"),
                physioRow.value("sbp").toString()
            );
            physioRow["sbp"] = sbp;
            physioRow["systolic"] = sbp;
        } else if (obj.contains("systolic")) {
            const QString systolic = jsonValueToString(
                obj.value("systolic"),
                physioRow.value("systolic").toString()
            );
            physioRow["systolic"] = systolic;
            physioRow["sbp"] = systolic;
        }

        if (obj.contains("dbp")) {
            const QString dbp = jsonValueToString(
                obj.value("dbp"),
                physioRow.value("dbp").toString()
            );
            physioRow["dbp"] = dbp;
            physioRow["diastolic"] = dbp;
        } else if (obj.contains("diastolic")) {
            const QString diastolic = jsonValueToString(
                obj.value("diastolic"),
                physioRow.value("diastolic").toString()
            );
            physioRow["diastolic"] = diastolic;
            physioRow["dbp"] = diastolic;
        }

        if (idx >= 0) {
            m_physioData[idx] = physioRow;
        } else {
            m_physioData.append(physioRow);
        }

        emit physioDataChanged();
    }

    // 2. 情绪数据
    if (dataType == "wristbandemotion" || obj.contains("pred_name")) {
        int eidx = findEmotionIndex(studentId);

        QVariantMap emotionRow;
        if (eidx >= 0) {
            emotionRow = m_emotionData[eidx].toMap();
        } else {
            emotionRow["studentId"] = studentId;
            emotionRow["name"] = studentNameOf(studentId);
            emotionRow["result"] = "-";
        }

        emotionRow["result"] = jsonValueToString(
            obj.value("pred_name"),
            emotionRow.value("result").toString()
        );

        if (eidx >= 0) {
            m_emotionData[eidx] = emotionRow;
        } else {
            m_emotionData.append(emotionRow);
        }

        emit emotionDataChanged();
        qDebug() << "SummaryController emotion updated:" << emotionRow;
    }

    // 3. 认知数据
    if (dataType == "rppg" || isMmwave || obj.contains("stress_state") || obj.contains("fatigue_state")) {
        int cidx = findCognitionIndex(studentId);

        QVariantMap cognitionRow;
        if (cidx >= 0) {
            cognitionRow = m_cognitionData[cidx].toMap();
        } else {
            cognitionRow["studentId"] = studentId;
            cognitionRow["name"] = studentNameOf(studentId);
            cognitionRow["stress"] = "-";
            cognitionRow["fatigue"] = "-";
        }

        if (obj.contains("stress_state")) {
            cognitionRow["stress"] = jsonValueToString(
                obj.value("stress_state"),
                cognitionRow.value("stress").toString()
            );
        }

        if (obj.contains("fatigue_state")) {
            cognitionRow["fatigue"] = jsonValueToString(
                obj.value("fatigue_state"),
                cognitionRow.value("fatigue").toString()
            );
        }

        if (cidx >= 0) {
            m_cognitionData[cidx] = cognitionRow;
        } else {
            m_cognitionData.append(cognitionRow);
        }

        emit cognitionDataChanged();
    }

    // 4. IBI 群体指标：按最新文档方案
    if (isMmwave &&
        obj.contains("ibi_30s_ms") &&
        obj.contains("ibi_valid_count") &&
        obj.contains("ibi_window_end_timestamp") &&
        obj.contains("is_human_present")) {

        updateIbiFrame(obj);

        const qint64 targetRefEndTs =
            static_cast<qint64>(obj.value("ibi_window_end_timestamp").toDouble());

        recomputeIbiMetrics(targetRefEndTs);
    }
}