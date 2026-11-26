#ifndef TASKS_HTTPREQUESTTASK_H_
#define TASKS_HTTPREQUESTTASK_H_

#include "../FreeRTOS/Task.h"
#include "../Interfaces/FreeRTOS/IQueue.h"
#include "../Models/MeasurementRequest.h"
#include "../Services/Api/ApiClient.h"
#include <stdint.h>

class EspAtDriver;
class LcdDisplayTask;

/**
 * Owns the WiFi module and posts the measurements the rest of the system
 * finishes.
 *
 * Measurements are handed over through a queue, so a task that cannot afford
 * to wait for the network, such as the one taking them, drops the measurement
 * here and goes straight back to its own work. This task is then the one that
 * blocks while the exchange takes place.
 *
 * A task that can afford to wait does not need this one at all: the API client
 * is blocking and thread-safe, so calling it directly is just as valid.
 *
 * The module is brought up and joined to the network before the loop starts,
 * and rejoined on its own if the network is lost later. The session is opened
 * right after joining, so the first measurement finds it already there.
 */
class HttpRequestTask : public Task
{
public:
    /** Measurements that can be waiting at once before the queue rejects more. */
    static constexpr uint32_t QueueDepth = 4;

    /**
     * @param apiClient The client the measurements are posted through.
     * @param driver The module the client talks through, joined by this task.
     * @param ssid Name of the network to join.
     * @param password Password of the network to join.
     * @param lcdDisplayTask Where the network bring up is announced. May be null.
     * @param reportResults Whether the outcome of every post is shown on the
     *        display. Turn it off when the display belongs to something else.
     */
    HttpRequestTask(ApiClient *apiClient, EspAtDriver *driver,
                    const char *ssid, const char *password,
                    LcdDisplayTask *lcdDisplayTask, bool reportResults = true);

    ~HttpRequestTask() override;

    /**
     * Queues a measurement and returns without waiting for it to be posted.
     *
     * @param measurement The measurement to post. It is copied into the queue,
     *        so the caller keeps no obligation over it.
     * @param timeoutMs Time to wait for room in the queue. Zero does not wait.
     *
     * @returns True when the measurement was queued. False when the queue is
     *          full, which means the network is not keeping up.
     */
    bool Enqueue(const MeasurementRequest &measurement, uint32_t timeoutMs = 0);

    /** Tells whether the module is currently joined to the network. */
    bool IsNetworkReady() const;

    /** Result of the last measurement that was posted. */
    ApiClient::ResultEnum GetLastResult() const;

protected:
    void SetupPeripherals() override;
    void Run() override;

private:
    ApiClient *apiClient;
    EspAtDriver *driver;
    const char *ssid;
    const char *password;
    LcdDisplayTask *lcdDisplayTask;
    IQueue<MeasurementRequest> *measurements;
    ApiClient::ResultEnum lastResult;
    bool networkReady;
    bool reportResults;

    /** Brings the module up and joins the network. */
    bool ConnectToNetwork();

    /** Opens the session, so the first measurement does not have to pay for it. */
    void OpenSession();

    /** Shows the outcome of a post on the display, when it is being reported. */
    void Report(ApiClient::ResultEnum result);

    /** Writes two lines on the display, when there is one. */
    void ShowStatus(const char *firstLine, const char *secondLine);
};

#endif /* TASKS_HTTPREQUESTTASK_H_ */
