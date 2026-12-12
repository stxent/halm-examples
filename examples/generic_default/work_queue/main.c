/*
 * generic_default/work_queue/main.c
 * Copyright (C) 2026 xent
 * Project is distributed under the terms of the GNU General Public License v3.0
 */

#include <halm/delay.h>
#include <halm/platform/generic/event_queue.h>
#include <halm/platform/generic/timer.h>
#include <check.h>
#include <uv.h>
#include <stdlib.h>
/*----------------------------------------------------------------------------*/
#define MAX_ITERATIONS  10
#define ORDER_TASKS     16
#define PROFILE_ENTRIES 4
#define WAIT_TIMEOUT_MS 5000
/*----------------------------------------------------------------------------*/
struct Context
{
  unsigned int executions;
  unsigned int failures;
};

struct OrderContext
{
  unsigned int executions;
  unsigned int order[ORDER_TASKS];
};

struct OrderEntry
{
  struct OrderContext *context;
  unsigned int index;
};

struct ProfileSnapshot
{
  struct WqTaskInfo records[PROFILE_ENTRIES];
  size_t entries;
};
/*----------------------------------------------------------------------------*/
static void collectProfile(void *, const struct WqTaskInfo *);
static void drainLoop(void);
static const struct WqTaskInfo *findProfileTask(const struct ProfileSnapshot *,
    void (*)(void *));
static bool isTestFinished(void *);
static void onTimerOverflow(void *);
static void orderedTask(void *);
static void periodicTask(void *);
static void profiledTaskA(void *);
static void profiledTaskB(void *);
static bool waitForCompletion(bool (*)(void *), void *, uint64_t);
/*----------------------------------------------------------------------------*/
static void collectProfile(void *argument, const struct WqTaskInfo *info)
{
  struct ProfileSnapshot * const snapshot = argument;

  ck_assert_uint_lt(snapshot->entries, PROFILE_ENTRIES);
  snapshot->records[snapshot->entries] = *info;
  ++snapshot->entries;
}
/*----------------------------------------------------------------------------*/
static void drainLoop(void)
{
  uv_run(uv_default_loop(), UV_RUN_DEFAULT);
}
/*----------------------------------------------------------------------------*/
static const struct WqTaskInfo *findProfileTask(
    const struct ProfileSnapshot *snapshot, void (*task)(void *))
{
  for (size_t i = 0; i < snapshot->entries; ++i)
  {
    if (snapshot->records[i].task == task)
      return &snapshot->records[i];
  }

  return nullptr;
}
/*----------------------------------------------------------------------------*/
static bool isTestFinished(void *argument)
{
  struct Context * const context = argument;
  return context->executions >= MAX_ITERATIONS;
}
/*----------------------------------------------------------------------------*/
static void onTimerOverflow(void *argument)
{
  struct Context * const context = argument;

  if (context->executions < MAX_ITERATIONS
      && wqAdd(WQ_DEFAULT, periodicTask, context) != E_OK)
  {
    ++context->failures;
  }
}
/*----------------------------------------------------------------------------*/
static void orderedTask(void *argument)
{
  const struct OrderEntry * const entry = argument;
  struct OrderContext * const context = entry->context;

  context->order[context->executions] = entry->index;
  ++context->executions;
}
/*----------------------------------------------------------------------------*/
static void periodicTask(void *argument)
{
  struct Context * const context = argument;
  ++context->executions;
}
/*----------------------------------------------------------------------------*/
static void profiledTaskA(void *argument)
{
  struct Context * const context = argument;

  mdelay(1);
  ++context->executions;
}
/*----------------------------------------------------------------------------*/
static void profiledTaskB(void *argument)
{
  struct Context * const context = argument;
  ++context->executions;
}
/*----------------------------------------------------------------------------*/
static bool waitForCompletion(bool (*condition)(void *), void *argument,
    uint64_t ms)
{
  uv_loop_t * const loop = uv_default_loop();
  const uint64_t deadline = uv_now(loop) + ms;

  do
  {
    uv_run(loop, UV_RUN_NOWAIT);

    if (condition(argument))
      return true;

    udelay(1000);
  }
  while (uv_now(loop) < deadline);

  uv_run(loop, UV_RUN_NOWAIT);

  return condition(argument);
}
/*----------------------------------------------------------------------------*/
START_TEST(testCallbackOrdering)
{
  WQ_DEFAULT = init(EventQueue, nullptr);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct OrderContext context = {0};
  struct OrderEntry entries[ORDER_TASKS];

  for (unsigned int i = 0; i < ORDER_TASKS; ++i)
  {
    entries[i].context = &context;
    entries[i].index = i;

    ck_assert_uint_eq(wqAdd(WQ_DEFAULT, orderedTask, &entries[i]), E_OK);
  }

  drainLoop();
  wqStop(WQ_DEFAULT);

  ck_assert_uint_eq(context.executions, ORDER_TASKS);

  for (unsigned int i = 0; i < ORDER_TASKS; ++i)
    ck_assert_uint_eq(context.order[i], i);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testDirectAdd)
{
  WQ_DEFAULT = init(EventQueue, nullptr);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context context = {0};
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, periodicTask, &context), E_OK);
  drainLoop();

  ck_assert_uint_eq(context.executions, 1);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testNullCallback)
{
  WQ_DEFAULT = init(EventQueue, nullptr);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context context = {0};

  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, nullptr, nullptr), E_VALUE);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, nullptr, &context), E_VALUE);

  drainLoop();
  wqStop(WQ_DEFAULT);

  ck_assert_uint_eq(context.executions, 0);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testPeriodicWorkQueue)
{
  WQ_DEFAULT = init(EventQueue, nullptr);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context context = {0};
  struct Timer * const timer = init(Timer, nullptr);
  ck_assert_ptr_nonnull(timer);
  timerSetOverflow(timer, timerGetFrequency(timer) / 10);
  timerSetCallback(timer, onTimerOverflow, &context);
  timerEnable(timer);

  const bool finished = waitForCompletion(isTestFinished, &context,
      WAIT_TIMEOUT_MS);

  timerDisable(timer);
  deinit(timer);

  drainLoop();
  wqStop(WQ_DEFAULT);

  ck_assert(finished == true);
  ck_assert_uint_eq(context.failures, 0);
  ck_assert_uint_eq(context.executions, MAX_ITERATIONS);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testProfile)
{
  static const struct EventQueueConfig config = {
      .size = PROFILE_ENTRIES
  };

  WQ_DEFAULT = init(EventQueue, &config);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context contextA = {0};
  struct Context contextB = {0};
  struct ProfileSnapshot snapshot;

  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskA, &contextA), E_OK);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskB, &contextB), E_OK);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskA, &contextA), E_OK);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskB, &contextB), E_OK);

  snapshot = (struct ProfileSnapshot){0};
  wqProfile(WQ_DEFAULT, collectProfile, &snapshot, false);
  ck_assert_uint_eq(snapshot.entries, 2);
  ck_assert_uint_eq(contextA.executions, 0);
  ck_assert_uint_eq(contextB.executions, 0);

  for (size_t i = 0; i < snapshot.entries; ++i)
  {
    ck_assert_uint_eq(snapshot.records[i].count, 0);
    ck_assert_uint_eq(snapshot.records[i].execution.total, 0);
    ck_assert_uint_eq(snapshot.records[i].latency.total, 0);
  }

  drainLoop();

  snapshot = (struct ProfileSnapshot){0};
  wqProfile(WQ_DEFAULT, collectProfile, &snapshot, false);
  ck_assert_uint_eq(snapshot.entries, 2);
  ck_assert_uint_eq(contextA.executions, 2);
  ck_assert_uint_eq(contextB.executions, 2);

  const struct WqTaskInfo * const infoTaskA =
      findProfileTask(&snapshot, profiledTaskA);
  const struct WqTaskInfo * const infoTaskB =
      findProfileTask(&snapshot, profiledTaskB);

  ck_assert_ptr_nonnull(infoTaskA);
  ck_assert_ptr_nonnull(infoTaskB);
  ck_assert_uint_eq(infoTaskA->count, 2);
  ck_assert_uint_eq(infoTaskB->count, 2);

  /* Two iterations, each iteration takes 1000 us */
  ck_assert_uint_gt(infoTaskA->execution.total, infoTaskA->execution.max);
  /* Two iterations without delay */
  ck_assert_uint_ge(infoTaskB->execution.total, infoTaskB->execution.max);

  /* Task A takes 1000 us, Task B ends immediately */
  ck_assert_uint_ge(infoTaskA->execution.min, 1000);
  ck_assert_uint_lt(infoTaskB->execution.max, 1000);

  /* Second pair of iterations waits for more than 1000 us */
  ck_assert_uint_gt(infoTaskA->latency.total, 1000);
  ck_assert_uint_gt(infoTaskB->latency.total, 1000);

  wqStop(WQ_DEFAULT);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testProfileUniqueArguments)
{
  static const struct EventQueueConfig config = {
      .size = PROFILE_ENTRIES
  };

  WQ_DEFAULT = init(EventQueue, &config);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context context1 = {0};
  struct Context context2 = {0};
  struct ProfileSnapshot snapshot = {0};
  struct WqInfo statistics = {0};

  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskA, &context1), E_OK);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskA, &context2), E_OK);
  ck_assert_uint_eq(wqAdd(WQ_DEFAULT, profiledTaskA, &context1), E_OK);

  drainLoop();
  ck_assert_uint_eq(context1.executions, 2);
  ck_assert_uint_eq(context2.executions, 1);

  wqProfile(WQ_DEFAULT, collectProfile, &snapshot, true);
  ck_assert_uint_eq(snapshot.entries, 2);
  ck_assert_uint_eq(snapshot.records[0].count + snapshot.records[1].count, 3);
  ck_assert(snapshot.records[0].task == profiledTaskA);
  ck_assert(snapshot.records[1].task == profiledTaskA);

  wqStatistics(WQ_DEFAULT, &statistics);
  ck_assert_uint_eq(statistics.rejects, 0);

  wqStop(WQ_DEFAULT);
  deinit(WQ_DEFAULT);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testRepeatedTaskScheduling)
{
  WQ_DEFAULT = init(EventQueue, nullptr);
  ck_assert_ptr_nonnull(WQ_DEFAULT);
  ck_assert_uint_eq(wqStart(WQ_DEFAULT), E_OK);

  struct Context context = {0};

  for (unsigned int round = 0; round < 3; ++round)
  {
    ck_assert_uint_eq(wqAdd(WQ_DEFAULT, periodicTask, &context), E_OK);
    ck_assert_uint_eq(context.executions, round);

    drainLoop();

    ck_assert_uint_eq(context.executions, round + 1);
  }

  wqStop(WQ_DEFAULT);
}
END_TEST
/*----------------------------------------------------------------------------*/
WqCounter wqGetTime(void)
{
  return (WqCounter)(uv_hrtime() / 1000);
}
/*----------------------------------------------------------------------------*/
int main(int, char *[])
{
  Suite * const suite = suite_create("WorkQueue");
  TCase * const testcase = tcase_create("Core");

  tcase_add_test(testcase, testCallbackOrdering);
  tcase_add_test(testcase, testDirectAdd);
  tcase_add_test(testcase, testNullCallback);
  tcase_add_test(testcase, testPeriodicWorkQueue);
  tcase_add_test(testcase, testProfile);
  tcase_add_test(testcase, testProfileUniqueArguments);
  tcase_add_test(testcase, testRepeatedTaskScheduling);
  suite_add_tcase(suite, testcase);

  SRunner * const runner = srunner_create(suite);

  srunner_run_all(runner, CK_NORMAL);
  const int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed > 0 ? EXIT_FAILURE : EXIT_SUCCESS;
}
