#ifndef TEST_COMM_TASKS_H
#define TEST_COMM_TASKS_H

#include "gw_types.h"
#include "safe_queue.h"
#include "sx1278_wiringpi.h"

void test_comm_task_rx(int channelId, SX1278_WiringPi* radio, SafeQueue<TestPacket>* queue);
void test_comm_task_logger(SafeQueue<TestPacket>* queue);

#endif // TEST_COMM_TASKS_H
