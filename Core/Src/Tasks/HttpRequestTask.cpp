#include "HttpRequestTask.h"
#include "../Drivers/Wifi/EspAtDriver.h"
#include "../FreeRTOS/TypedQueue.h"
#include "LcdDisplayTask.h"
#include <stdio.h>
#include <string.h>

/**
 * Room the task needs.
 *
 * The measurement it pulls from the queue is small, but the whole exchange
 * runs on this stack: the API client, the HTTP client under it and the AT
 * driver under that one all lay their text out with the formatting functions
 * of the standard library, which are not shy about the stack they take.
 */
static const uint16_t StackDepth = 768;

HttpRequestTask::HttpRequestTask(ApiClient *apiClient, EspAtDriver *driver,
                                 const char *ssid, const char *password,
                                 LcdDisplayTask *lcdDisplayTask, bool reportResults) : Task("HttpRequest", StackDepth)
{
    this->apiClient = apiClient;
    this->driver = driver;
    this->ssid = ssid;
    this->password = password;
    this->lcdDisplayTask = lcdDisplayTask;
    this->lastResult = ApiClient::ResultEnum::Success;
    this->networkReady = false;
    this->reportResults = reportResults;

    // The concrete queue is built here so the FreeRTOS headers stay out of the
    // header of this task, as the rest of the project does.
    this->measurements = new Queue<MeasurementRequest, QueueDepth>();
}

HttpRequestTask::~HttpRequestTask()
{
    delete measurements;
}

bool HttpRequestTask::Enqueue(const MeasurementRequest &measurement, uint32_t timeoutMs)
{
    return measurements->Send(measurement, timeoutMs);
}

bool HttpRequestTask::IsNetworkReady() const { return networkReady; }

ApiClient::ResultEnum HttpRequestTask::GetLastResult() const { return lastResult; }

void HttpRequestTask::SetupPeripherals()
{
    // Bringing the module up takes seconds, which is why it happens here and
    // not before the scheduler started: the rest of the system already runs.
    if (ConnectToNetwork())
        OpenSession();
}

void HttpRequestTask::Run()
{
    MeasurementRequest measurement;

    // Blocks until a measurement is finished, so the task never polls.
    if (!measurements->Receive(measurement))
        return;

    if (!networkReady && !ConnectToNetwork())
    {
        lastResult = ApiClient::ResultEnum::TransportFailed;
        Report(lastResult);
        return;
    }

    lastResult = apiClient->SendMeasurement(measurement);

    // A network dropped in the meantime shows up as a request that never made
    // it to the server, and is worth one attempt at rejoining before the
    // measurement is given up on. The session survives the rejoin, and the
    // client renews it on its own if it turns out it did not.
    if (lastResult == ApiClient::ResultEnum::TransportFailed)
    {
        networkReady = false;

        if (ConnectToNetwork())
            lastResult = apiClient->SendMeasurement(measurement);
    }

    Report(lastResult);
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

bool HttpRequestTask::ConnectToNetwork()
{
    networkReady = false;

    // Bringing the module up takes seconds and is the first thing that can
    // fail, so every step is reported: a display left on one of them tells
    // exactly how far the module got instead of only that there is no network.
    ShowStatus("WiFi: reset", "");

    if (!driver->Initialize())
    {
        ShowStatus("WiFi: modulo", "sin respuesta");
        return false;
    }

    ShowStatus("WiFi: uniendo", ssid);

    networkReady = driver->ConnectToWifi(ssid, password);
    ShowStatus(networkReady ? "WiFi: OK" : "WiFi: sin red", networkReady ? "" : ssid);

    return networkReady;
}

void HttpRequestTask::OpenSession()
{
    // Logging in now costs nothing anybody is waiting for, and takes the login
    // out of the way of the first measurement, which arrives already finished.
    ShowStatus("API: ingresando", "");

    ApiClient::ResultEnum result = apiClient->Authenticate();

    // A login that failed is not retried here: the network may well come up
    // later, and the client opens the session on its own the first time a
    // measurement needs it.
    if (result == ApiClient::ResultEnum::Success)
        ShowStatus("API: sesion OK", "");
    else
        ShowStatus("API: sin sesion", ApiClient::GetResultName(result));
}

void HttpRequestTask::Report(ApiClient::ResultEnum result)
{
    if (!reportResults)
        return;

    if (result == ApiClient::ResultEnum::Success)
        ShowStatus("Envio: OK", "");
    else
        ShowStatus("Envio: error", ApiClient::GetResultName(result));
}

void HttpRequestTask::ShowStatus(const char *firstLine, const char *secondLine)
{
    if (lcdDisplayTask == nullptr)
        return;

    lcdDisplayTask->Show(firstLine, secondLine);
}
