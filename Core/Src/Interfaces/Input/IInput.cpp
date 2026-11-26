#include "IInput.h"
#include "../../FreeRTOS/Semaphore.h"

IInput::IInput(ModeEnum mode, uint8_t bounces, uint32_t periodMs) : Task("Input", Task::DefaultStack, Task::PriorityLow)
{
  this->mode = mode;
  this->bounces = bounces;
  this->counter = 0;
  this->status = false;
  this->periodMs = periodMs;
  this->lastWake = 0;
  this->edgeSemaphore = nullptr;
  this->changeSemaphore = new BinarySemaphore();

  if (mode == ModeEnum::Interrupt)
    edgeSemaphore = new BinarySemaphore();
}

IInput::~IInput()
{
  delete edgeSemaphore;
  delete changeSemaphore;
}

void IInput::Start() { Task::Start(); }

void IInput::SetupPeripherals()
{
  lastWake = Task::GetTickMs();
  status = PinGet();
}

void IInput::Run()
{
  bool previousStatus = status;

  if (mode == ModeEnum::Interrupt)
  {
    // Block until the ISR reports an edge, then let the contact settle before
    // sampling the level that counts.
    edgeSemaphore->Take(ISemaphore::WaitForever);
    Task::Delay(periodMs);
    status = PinGet();
    counter = 0;
  }
  else
  {
    Task::DelayUntil(lastWake, periodMs);
    Update();
  }

  if (status != previousStatus)
    changeSemaphore->Give();
}

void IInput::Update()
{
  if (status != PinGet())
  {
    if (++counter >= bounces)
    {
      status = !status;
      counter = 0;
    }
  }
  else
    counter = 0;
}

bool IInput::WaitForChange(uint32_t timeoutMs) { return changeSemaphore->Take(timeoutMs); }

void IInput::HandleEdge()
{
  if (edgeSemaphore != nullptr)
    edgeSemaphore->GiveFromISR();
}

bool IInput::Get() const { return status; }
