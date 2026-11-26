#ifndef TASKS_LCDDISPLAYTASK_H_
#define TASKS_LCDDISPLAYTASK_H_

#include "../FreeRTOS/Task.h"
#include <stdint.h>

class ICharacterDisplay;
class IMutex;

/**
 * Owns a character display and keeps on it whatever it was last asked to show.
 *
 * The display has a single owner, so two tasks writing at the same time cannot
 * end up interleaving their text on the screen: they call Show() instead, and
 * this task redraws. It only wakes up when the content actually changed.
 *
 * The power up sequence needs timed waits, so it runs inside the task instead
 * of blocking the system before the scheduler starts.
 */
class LcdDisplayTask : public Task
{
public:
    /** Geometry of the display this task drives. */
    static constexpr uint8_t RowCount = 2;
    static constexpr uint8_t ColumnCount = 16;

    LcdDisplayTask(ICharacterDisplay *display, const char *message);
    ~LcdDisplayTask() override;

    /**
     * Replaces what the display shows. The text is copied, so the caller keeps
     * no obligation over it, and a line longer than the display is cut to fit.
     *
     * Thread-safe: may be called from any task, and returns without waiting
     * for the display, which is redrawn by this task.
     *
     * @param firstLine Text for the top row.
     * @param secondLine Text for the bottom row. Null leaves it empty.
     */
    void Show(const char *firstLine, const char *secondLine = nullptr);

protected:
    void SetupPeripherals() override;
    void Run() override;

private:
    ICharacterDisplay *display;
    IMutex *mutex;
    char lines[RowCount][ColumnCount + 1];

    /** Copies a line into the given row, cutting it to the display width. */
    void SetLine(uint8_t row, const char *text);

    /** Writes the current content on the display. */
    void Render();
};

#endif /* TASKS_LCDDISPLAYTASK_H_ */
