/* Includes ------------------------------------------------------------------*/
#include "ExecuteMainProgram.h"
#include "../Program.h"

void ExecuteMainProgram()
{
	Program::SetupPeripherals();
	Program::SetupTasks();
	Program::Start();
}
