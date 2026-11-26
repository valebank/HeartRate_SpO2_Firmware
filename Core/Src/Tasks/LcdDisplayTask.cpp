#include "LcdDisplayTask.h"
#include "../FreeRTOS/Mutex.h"
#include "../Interfaces/Display/ICharacterDisplay.h"
#include <string.h>

/** Value carried by the notification that asks for a redraw. */
static const uint32_t RedrawCommand = 1;

LcdDisplayTask::LcdDisplayTask(ICharacterDisplay *display, const char *message) : Task("LcdDisplay")
{
    this->display = display;
    this->mutex = new Mutex();

    for (uint8_t row = 0; row < RowCount; row++)
        lines[row][0] = '\0';

    SetLine(0, message);
}

LcdDisplayTask::~LcdDisplayTask()
{
    delete mutex;
}

void LcdDisplayTask::Show(const char *firstLine, const char *secondLine)
{
    mutex->Lock();
    SetLine(0, firstLine);
    SetLine(1, secondLine);
    mutex->Unlock();

    // The drawing itself belongs to this task, so the caller is free to go on
    // with its own work while the display catches up.
    Notify(RedrawCommand);
}

void LcdDisplayTask::SetupPeripherals()
{
    display->Initialize();

    // Whatever was set before the scheduler started is shown right away.
    Render();
}

void LcdDisplayTask::Run()
{
    uint32_t command = 0;

    // Blocks until there is something new to show, so the display is touched
    // only when its content actually changed.
    if (!WaitForNotification(command))
        return;

    Render();
}

void LcdDisplayTask::SetLine(uint8_t row, const char *text)
{
    if (row >= RowCount)
        return;

    if (text == nullptr)
    {
        lines[row][0] = '\0';
        return;
    }

    strncpy(lines[row], text, ColumnCount);
    lines[row][ColumnCount] = '\0';
}

void LcdDisplayTask::Render()
{
    char snapshot[RowCount][ColumnCount + 1];

    // The content is copied out before the display is touched, so a task
    // calling Show() meanwhile cannot change the text halfway through a draw.
    mutex->Lock();

    for (uint8_t row = 0; row < RowCount; row++)
        strcpy(snapshot[row], lines[row]);

    mutex->Unlock();

    display->Clear();

    for (uint8_t row = 0; row < RowCount; row++)
    {
        if (snapshot[row][0] == '\0')
            continue;

        display->SetCursor(row, 0);
        display->WriteString(snapshot[row]);
    }
}
