#ifndef GW_LOGGER_H
#define GW_LOGGER_H

#include <string>
#include "gw_types.h"
#include "safe_queue.h"

void task_logger(SafeQueue<LoRaPacket>* queue, std::string initialCsvPath, std::string initialTxtPath);

#endif // GW_LOGGER_H
