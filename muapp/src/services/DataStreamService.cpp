#include "DataStreamService.h"

#include <QtCore/QDebug>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QLoggingCategory>
#include <QtCore/QPointer>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtCore/QVariant>
#include <QtCore/QJsonArray>

#include "model/serialize.h"
#include "network/WebsocketMgr.h"

namespace {
    constexpr const char* kDataStreamKeyPrefix = "datastream";
    constexpr const char* kWebsocketUrl = "ws://localhost:8000/datastream/ws";

    QString connectionKeyFor(const QObject* obj)
    {
        return QString("%1_%2")
            .arg(kDataStreamKeyPrefix)
            .arg(static_cast<qulonglong>(reinterpret_cast<quintptr>(obj)), 0, 16);
    }
}

Q_LOGGING_CATEGORY(dsService, "Services.DataStreamService")

DataStreamService::DataStreamService(QObject* parent) : QObject(parent) {
    m_emotion_model = new EmotionModel(this);
}

EmotionModel* DataStreamService::emotionModel() const {
    return m_emotion_model;
}

DataStreamService::~DataStreamService() {
    const QString key = connectionKeyFor(this);

    if (MuWebsocketMgr.hasConnection(key)) {
        MuWebsocketMgr.removeConnection(key);
    }
}

void DataStreamService::classBegin() {
}

void DataStreamService::componentComplete() {
    start();
}

QString DataStreamService::subStudentId() const {
    return m_subStudentId;
}

void DataStreamService::setSubStudentId(const QString& studentId) {
    if (m_subStudentId == studentId) {
        return;
    }

    const QString oldStudentId = m_subStudentId;
    m_subStudentId = studentId;
    emit subStudentIdChanged(studentId);

    qDebug() << "subStudentId changed:" << oldStudentId << "->" << m_subStudentId
             << "connectionKey =" << connectionKeyFor(this);

    if (m_status == Online && !m_subStudentId.isEmpty()) {
        subscribe(m_subStudentId, m_subDataType);
    }
}

DataStreamService::DataType DataStreamService::subDataType() const {
    return m_subDataType;
}

void DataStreamService::setSubDataType(const DataType type) {
    if (m_subDataType == type) {
        return;
    }

    const DataType oldType = m_subDataType;
    m_subDataType = type;
    emit subDataTypeChanged(type);

    qDebug() << "subDataType changed:" << QVariant::fromValue(oldType).toString()
             << "->" << QVariant::fromValue(m_subDataType).toString()
             << "connectionKey =" << connectionKeyFor(this);

    if (m_status == Online && !m_subStudentId.isEmpty()) {
        subscribe(m_subStudentId, m_subDataType);
    }
}

void DataStreamService::resubscribe() {
    if (m_status != Online) {
        qDebug() << "Cannot resubscribe, websocket is offline."
                 << "connectionKey =" << connectionKeyFor(this);
        return;
    }

    if (m_subStudentId.isEmpty()) {
        qDebug() << "Cannot resubscribe, subStudentId is empty."
                 << "connectionKey =" << connectionKeyFor(this);
        return;
    }

    subscribe(m_subStudentId, m_subDataType);
}

DataStreamService::Status DataStreamService::status() const {
    return m_status;
}

int DataStreamService::connectTimes() const {
    return m_connectTimes;
}

void DataStreamService::setStatus(const Status status) {
    if (m_status == status) {
        return;
    }

    m_status = status;
    emit statusChanged(status);
}

void DataStreamService::setConnectTimes(const int times) {
    if (m_connectTimes == times) {
        return;
    }

    m_connectTimes = times;
    emit connectTimesChanged(times);
}

void DataStreamService::start() {
    const QString key = connectionKeyFor(this);

    if (MuWebsocketMgr.hasConnection(key)) {
        // qDebug() << "WebSocket already exists, key =" << key;
        return;
    }

    MuWebsocketMgr.setReconnectParam({.maxAttempts = 0, .baseNumber = 1}); // infinite reconnect
    MuWebsocketMgr.createConnection(key, QUrl(kWebsocketUrl));

    attachClientSignals(key);

    MuWebsocketMgr.open(key);

    // qDebug() << "DataStreamService started, key =" << key
    //          << "url =" << kWebsocketUrl;
}

void DataStreamService::subscribe(const QString& studentId, const DataType type) {
    const QString key = connectionKeyFor(this);

    if (m_status == Offline) {
        // qCDebug(dsService) << "Cannot subscribe, WebSocket is not connected."
        //                    << "key =" << key
        //                    << "studentId =" << studentId;
        return;
    }

    const QString typeStr = QVariant::fromValue(type).toString().toLower();

    qCDebug(dsService) << "发送订阅请求：连接=" << key
                       << "学生ID=" << studentId
                       << "类型=" << typeStr;

    MuWebsocketMgr.sendJson(key, {
        {"msg_type", "subscribe"},
        {
            "subscriptions", QJsonObject{
                {studentId, typeStr}
            }
        }
    });
}

void DataStreamService::attachClientSignals(const QString& key) {
    const QPointer<WebsocketClient> client = MuWebsocketMgr.client(key);

    if (!client) {
        qCDebug(dsService) << "WebSocket client is null, key =" << key;
        return;
    }

    connect(client, &WebsocketClient::textReceived,
            this, &DataStreamService::handleTextMessage);

    connect(client, &WebsocketClient::binaryReceived,
            this, &DataStreamService::handleBinaryMessage);

    connect(client, &WebsocketClient::statusChanged,
            this,
            [this, key](const WebsocketClient::Status status) {
        switch (status) {
            case WebsocketClient::Closed:
            case WebsocketClient::Closing: {
                qDebug() << "WebSocket offline, key =" << key;
                setStatus(Offline);
                break;
            }

            case WebsocketClient::Open: {
                qDebug() << "WebSocket online, key =" << key
                         << "subStudentId =" << m_subStudentId;

                setStatus(Online);

                if (!m_subStudentId.isEmpty()) {
                    subscribe(m_subStudentId, m_subDataType);
                }

                break;
            }

            default: {
                qDebug() << "WebSocket connecting, key =" << key;
                setStatus(Connecting);
                break;
            }
        }
    });

    connect(client, &WebsocketClient::reconnectAttemptsChanged,
            this, &DataStreamService::setConnectTimes);

    connect(client, &WebsocketClient::errorOccurred,
            this,
            [key](const QAbstractSocket::SocketError error, const QString& errorString) {
        qCDebug(dsService).noquote()
            << QString("WebSocket error occurred, key=%1, error=%2, message=%3")
                  .arg(key)
                  .arg(error)
                  .arg(errorString);
    });
}

void DataStreamService::handleBcg(const QJsonObject& obj, const QString& student_id)
{
    QJsonArray heartWave = obj["heart_waveform"].toArray();

    // qDebug() << "====== BCG Received ======"
    //          << "connectionKey =" << connectionKeyFor(this)
    //          << "student_id =" << student_id
    //          << "heart_waveform size =" << heartWave.size();

    emit bcgReceived(obj, student_id);
}

void DataStreamService::handleMmwav(const QJsonObject& obj, const QString& student_id)
{
    QJsonArray heartWave = obj["heart_wave_filtered"].toArray();
    QJsonArray breathWave = obj["breath_wave_filtered"].toArray();

    // qDebug() << "====== MMWAV Received ======"
    //          << "connectionKey =" << connectionKeyFor(this)
    //          << "student_id =" << student_id
    //          << "heart_wave_filtered size =" << heartWave.size()
    //          << "breath_wave_filtered size =" << breathWave.size();

    emit mmwavReceived(obj, student_id);
}

void DataStreamService::handleRppg(const QJsonObject& obj, const QString& student_id)
{
    QJsonArray heartWave = obj["heart_waveform"].toArray();
    //
    // qDebug() << "====== RPPG Received ======"
    //          << "connectionKey =" << connectionKeyFor(this)
    //          << "student_id =" << student_id
    //          << "heart_waveform size =" << heartWave.size();

    emit rppgReceived(obj, student_id);
}

void DataStreamService::handleWristband(const QJsonObject& obj, const QString& student_id)
{
    QJsonObject fixedObj = obj;

    // =========================================================
    // 1. 兼容旧前端 WristbandPacket::fromJsonObject()
    // 旧前端需要字段：
    //   ppg
    //   pulseWaveDatas
    //   gsrs
    //   accDatas
    // =========================================================

    // heart_rate -> ppg
    if (!fixedObj.contains("ppg")) {
        fixedObj["ppg"] = fixedObj["heart_rate"].toDouble();
    }

    // raw_calib_data -> pulseWaveDatas
    // 后端格式：
    //   raw_calib_data: [[raw, filtered], ...]
    // 前端需要：
    //   pulseWaveDatas: [{"rawVal": raw, "filtedVal": filtered}, ...]
    if (!fixedObj.contains("pulseWaveDatas")) {
        QJsonArray pulseWaveDatas;
        const QJsonArray rawCalibData = fixedObj["raw_calib_data"].toArray();

        for (const QJsonValue& v : rawCalibData) {
            const QJsonArray item = v.toArray();
            if (item.size() < 2) {
                continue;
            }

            QJsonObject wave;
            wave["rawVal"] = item.at(0).toDouble();
            wave["filtedVal"] = item.at(1).toDouble();

            pulseWaveDatas.append(wave);
        }

        fixedObj["pulseWaveDatas"] = pulseWaveDatas;
    }

    // gsr -> gsrs
    // 后端格式：
    //   gsr: [0.0061, 0.0061, ...]
    // 前端需要：
    //   gsrs: [0.0061, 0.0061, ...]
    if (!fixedObj.contains("gsrs")) {
        fixedObj["gsrs"] = fixedObj["gsr"].toArray();
    }

    // sensor_data -> accDatas
    // 后端格式：
    //   sensor_data: [[x, y, z], ...]
    // 前端需要：
    //   accDatas: [{"x": x, "y": y, "z": z}, ...]
    if (!fixedObj.contains("accDatas")) {
        QJsonArray accDatas;
        const QJsonArray sensorData = fixedObj["sensor_data"].toArray();

        for (const QJsonValue& v : sensorData) {
            const QJsonArray item = v.toArray();
            if (item.size() < 3) {
                continue;
            }

            QJsonObject acc;
            acc["x"] = item.at(0).toDouble();
            acc["y"] = item.at(1).toDouble();
            acc["z"] = item.at(2).toDouble();

            accDatas.append(acc);
        }

        fixedObj["accDatas"] = accDatas;
    }

    // 如果后端 student_id 是 unknown，这里用订阅学生 ID 修正一下
    // 避免后续 BandViewController 根据 student_id 判断时对不上
    if (fixedObj["student_id"].toString().isEmpty()
        || fixedObj["student_id"].toString() == "unknown") {
        fixedObj["student_id"] = student_id.isEmpty() ? m_subStudentId : student_id;
    }

    // =========================================================
    // 2. 调试输出，确认前端已经拿到有效数据
    // =========================================================

    const QJsonArray pulseWaveDatas = fixedObj["pulseWaveDatas"].toArray();
    const QJsonArray gsrs = fixedObj["gsrs"].toArray();
    const QJsonArray accDatas = fixedObj["accDatas"].toArray();

    // qDebug() << "====== Wristband Received ======"
    //          << "connectionKey =" << connectionKeyFor(this)
    //          << "student_id =" << fixedObj["student_id"].toString()
    //          << "heart_rate =" << fixedObj["ppg"].toDouble()
    //          << "pulseWaveDatas size =" << pulseWaveDatas.size()
    //          << "gsrs size =" << gsrs.size()
    //          << "accDatas size =" << accDatas.size()
    //          << "keys =" << fixedObj.keys();

    // =========================================================
    // 3. 发给 QML / BandViewController
    // =========================================================

    emit wristbandJsonReceived(fixedObj, fixedObj["student_id"].toString());
}

void DataStreamService::handleTextMessage(const QString& text)
{
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());

    if (!doc.isObject()) {
        qDebug() << "DataStreamService received non-object JSON."
                 << "connectionKey =" << connectionKeyFor(this)
                 << "text =" << text.left(200);
        return;
    }

    QJsonObject obj = doc.object();

    QString student_id = obj["student_id"].toString();
    QString data_type  = obj["data_type"].toString();
    bool isSummary     = obj["summary"].toBool(false);

    if (isSummary) {
        // qDebug() << "====== Summary Result Received ======"
        //          << "connectionKey =" << connectionKeyFor(this)
        //          << "student_id =" << student_id
        //          << "data_type =" << data_type;

        emit summaryReceived(obj);
        return;
    }

    if (data_type == "bcg") {
        handleBcg(obj, student_id);
    }
    else if (data_type == "mmwave") {
        handleMmwav(obj, student_id);
    }
    else if (data_type == "rppg") {
        handleRppg(obj, student_id);
    }
    else if (data_type == "wristband") {
        handleWristband(obj, student_id);
    }
    else {
    //     qDebug() << "Unknown text data_type:"
    //              << data_type
    //              << "connectionKey =" << connectionKeyFor(this);
    }
}

void DataStreamService::handleBinaryMessage(const QByteArray& data) {
    try {
        const msgpack::object_handle oh = msgpack::unpack(data.constData(), data.size());
        auto msg_map = oh.get().as<std::map<QString, msgpack::object>>();

        if (!msg_map.contains("student_id")) {
            throw std::runtime_error("student_id field missing");
        }

        auto student_id = msg_map["student_id"].as<QString>();

        if (!msg_map.contains("data_type")) {
            throw std::runtime_error("data_type field missing");
        }

        auto data_type = msg_map["data_type"].as<QString>();

        if (!msg_map.contains("data")) {
            throw std::runtime_error("data field missing");
        }

        auto data_obj = msg_map["data"];

        if (data_type == "eeg") {
            auto eeg_data = data_obj.as<EEGPacket>();
            emit eegReceived(eeg_data, student_id);
        }
        else if (data_type == "wristbandemotion") {
            auto emotion_map = data_obj.as<std::map<std::string, msgpack::object>>();

            int pred_class = emotion_map["pred_class"].as<int>();
            QString pred_name = QString::fromStdString(
                emotion_map["pred_name"].as<std::string>()
            );

            Q_UNUSED(pred_class);

            qDebug().noquote() << QString(
                "====== Wristband Emotion Received ======\n"
                "connectionKey: %1\n"
                "student_id: %2\n"
                "pred_name: %3"
            )
            .arg(connectionKeyFor(this))
            .arg(student_id)
            .arg(pred_name);

            QMetaObject::invokeMethod(
                m_emotion_model,
                "updateEmotionData",
                Qt::QueuedConnection,
                Q_ARG(QString, pred_name)
            );
        }
        else {
            throw std::runtime_error("unknown data_type: " + data_type.toStdString());
        }
    }
    catch (const msgpack::type_error& e) {
        qCDebug(dsService) << QString("MessagePack type error: %1").arg(e.what());
    }
    catch (const std::exception& e) {
        qCDebug(dsService) << QString("Error processing binary message: %1").arg(e.what());
    }
}