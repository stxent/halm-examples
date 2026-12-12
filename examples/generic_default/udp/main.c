/*
 * generic_default/udp/main.c
 * Copyright (C) 2026 xent
 * Project is distributed under the terms of the GNU General Public License v3.0
 */

#include <halm/delay.h>
#include <halm/platform/generic/udp.h>
#include <check.h>
#include <uv.h>
#include <stdlib.h>
/*----------------------------------------------------------------------------*/
#define DEFAULT_ECHO_ADDRESS  "127.0.0.1"
#define DEFAULT_ECHO_PORT     21901
#define DEFAULT_SERVER_PORT   21900

/* Largest datagram the driver receives without truncation */
#define DATAGRAM_SIZE         1536
/* Bigger than the maximum UDP payload */
#define OVERSIZED_WRITE_SIZE  65535
/* Receive queue capacity inside the UDP driver */
#define QUEUE_CAPACITY        2048

#define MAX_ITERATIONS        10
#define MESSAGE_SIZE          16
#define DRAIN_WAIT_MS         50
#define RX_WAIT_MS            500
/*----------------------------------------------------------------------------*/
static void buildMessage(char *, unsigned int);
static void closeUdpInterface(struct Interface *);
static void drainBuffer(struct Interface *);
static void exchangeMessage(struct Interface *, unsigned int);
static void onNetworkData(void *);
static struct Interface *openUdpInterface(void);
static bool waitForData(struct Interface *, size_t, uint64_t);
/*----------------------------------------------------------------------------*/
static void buildMessage(char *buffer, unsigned int iteration)
{
  sprintf(buffer, "Test %09u\r\n", iteration);
}
/*----------------------------------------------------------------------------*/
static void closeUdpInterface(struct Interface *udp)
{
  deinit(udp);

  /* Process the pending uv_close callback of the poll handle */
  uv_run(uv_default_loop(), UV_RUN_DEFAULT);
}
/*----------------------------------------------------------------------------*/
static void drainBuffer(struct Interface *udp)
{
  uv_loop_t * const loop = uv_default_loop();
  const uint64_t deadline = uv_now(loop) + DRAIN_WAIT_MS;

  while (uv_now(loop) < deadline)
  {
    char buffer[DATAGRAM_SIZE];

    uv_run(loop, UV_RUN_NOWAIT);
    if (!ifRead(udp, buffer, sizeof(buffer)))
      udelay(1000);
  }
}
/*----------------------------------------------------------------------------*/
static void exchangeMessage(struct Interface *udp, unsigned int iteration)
{
  char rxBuffer[MESSAGE_SIZE];
  char txBuffer[MESSAGE_SIZE + 1];

  buildMessage(txBuffer, iteration);
  ck_assert_uint_eq(ifWrite(udp, txBuffer, MESSAGE_SIZE), MESSAGE_SIZE);

  ck_assert(waitForData(udp, MESSAGE_SIZE, RX_WAIT_MS));
  ck_assert_uint_eq(ifRead(udp, rxBuffer, MESSAGE_SIZE), MESSAGE_SIZE);
  ck_assert_mem_eq(rxBuffer, txBuffer, MESSAGE_SIZE);
}
/*----------------------------------------------------------------------------*/
static void onNetworkData(void *argument)
{
  *(int *)argument += 1;
}
/*----------------------------------------------------------------------------*/
static struct Interface *openUdpInterface(void)
{
  const struct UdpConfig config = {
      .clientAddress = DEFAULT_ECHO_ADDRESS,
      .clientPort = DEFAULT_ECHO_PORT,
      .serverAddress = nullptr,
      .serverPort = DEFAULT_SERVER_PORT
  };

  struct Interface * const udp = init(Udp, &config);

  ck_assert_ptr_nonnull(udp);
  return udp;
}
/*----------------------------------------------------------------------------*/
static bool waitForData(struct Interface *udp, size_t count, uint64_t ms)
{
  uv_loop_t * const loop = uv_default_loop();
  const uint64_t deadline = uv_now(loop) + ms;
  size_t available = 0;

  do
  {
    uv_run(loop, UV_RUN_NOWAIT);

    ck_assert_uint_eq(ifGetParam(udp, IF_RX_AVAILABLE, &available), E_OK);
    if (available >= count)
      return true;

    udelay(1000);
  }
  while (uv_now(loop) < deadline);

  uv_run(loop, UV_RUN_NOWAIT);
  ck_assert_uint_eq(ifGetParam(udp, IF_RX_AVAILABLE, &available), E_OK);

  return available >= count;
}
/*----------------------------------------------------------------------------*/
START_TEST(testCallbackNotification)
{
  struct Interface * const udp = openUdpInterface();
  char rxBuffer[MESSAGE_SIZE];
  char txBuffer[MESSAGE_SIZE + 1];
  int argument = 0;

  ifSetCallback(udp, onNetworkData, &argument);

  buildMessage(txBuffer, 0);
  ck_assert_uint_eq(ifWrite(udp, txBuffer, MESSAGE_SIZE), MESSAGE_SIZE);
  ck_assert(waitForData(udp, MESSAGE_SIZE, RX_WAIT_MS));
  ck_assert_uint_ge(argument, 1);
  ck_assert_uint_eq(ifRead(udp, rxBuffer, MESSAGE_SIZE), MESSAGE_SIZE);
  ck_assert_mem_eq(rxBuffer, txBuffer, MESSAGE_SIZE);

  closeUdpInterface(udp);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testInterfaceParameters)
{
  struct Interface * const udp = openUdpInterface();
  char txBuffer[MESSAGE_SIZE + 1];
  size_t value = 0;

  /* Queue state of a freshly opened interface */
  ck_assert_uint_eq(ifGetParam(udp, IF_RX_AVAILABLE, &value), E_OK);
  ck_assert_uint_eq(value, 0);
  ck_assert_uint_eq(ifGetParam(udp, IF_RX_PENDING, &value), E_OK);
  ck_assert_uint_eq(value, QUEUE_CAPACITY);

  /* Transmit state is always reported as empty */
  ck_assert_uint_eq(ifGetParam(udp, IF_TX_AVAILABLE, &value), E_OK);
  ck_assert_uint_eq(value, 0);
  ck_assert_uint_eq(ifGetParam(udp, IF_TX_PENDING, &value), E_OK);
  ck_assert_uint_eq(value, 0);

  /* Unsupported parameters */
  ck_assert_uint_eq(ifGetParam(udp, IF_RATE, &value), E_INVALID);
  ck_assert_uint_eq(ifSetParam(udp, IF_ENABLE, nullptr), E_INVALID);

  /* Queue accounting after write */
  buildMessage(txBuffer, 0);
  ck_assert_uint_eq(ifWrite(udp, txBuffer, MESSAGE_SIZE), MESSAGE_SIZE);
  ck_assert(waitForData(udp, MESSAGE_SIZE, RX_WAIT_MS));

  ck_assert_uint_eq(ifGetParam(udp, IF_RX_AVAILABLE, &value), E_OK);
  ck_assert_uint_eq(value, MESSAGE_SIZE);
  ck_assert_uint_eq(ifGetParam(udp, IF_RX_PENDING, &value), E_OK);
  ck_assert_uint_eq(value, QUEUE_CAPACITY - MESSAGE_SIZE);

  drainBuffer(udp);
  closeUdpInterface(udp);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testInvalidConfig)
{
  const struct UdpConfig missingClientPort = {
      .clientAddress = DEFAULT_ECHO_ADDRESS,
      .clientPort = 0,
      .serverAddress = nullptr,
      .serverPort = DEFAULT_SERVER_PORT
  };
  const struct UdpConfig missingClientAddress = {
      .clientAddress = nullptr,
      .clientPort = DEFAULT_ECHO_PORT,
      .serverAddress = nullptr,
      .serverPort = DEFAULT_SERVER_PORT
  };
  const struct UdpConfig badClientAddress = {
      .clientAddress = "256.256.256.256",
      .clientPort = DEFAULT_ECHO_PORT,
      .serverAddress = nullptr,
      .serverPort = DEFAULT_SERVER_PORT
  };
  const struct UdpConfig badServerAddress = {
      .clientAddress = DEFAULT_ECHO_ADDRESS,
      .clientPort = DEFAULT_ECHO_PORT,
      .serverAddress = "1.2.3",
      .serverPort = DEFAULT_SERVER_PORT
  };

  ck_assert_ptr_null(init(Udp, &missingClientPort));
  ck_assert_ptr_null(init(Udp, &missingClientAddress));
  ck_assert_ptr_null(init(Udp, &badClientAddress));
  ck_assert_ptr_null(init(Udp, &badServerAddress));
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testOversizedWrite)
{
  static const uint8_t txBuffer[OVERSIZED_WRITE_SIZE] = {0};

  struct Interface * const udp = openUdpInterface();
  size_t available = 0;

  /* A datagram beyond the UDP limit must be refused without side effects */
  ck_assert_uint_eq(ifWrite(udp, txBuffer, sizeof(txBuffer)), 0);

  uv_run(uv_default_loop(), UV_RUN_NOWAIT);
  ck_assert_uint_eq(ifGetParam(udp, IF_RX_AVAILABLE, &available), E_OK);
  ck_assert_uint_eq(available, 0);

  closeUdpInterface(udp);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testPortConflict)
{
  const struct UdpConfig config = {
      .clientAddress = DEFAULT_ECHO_ADDRESS,
      .clientPort = DEFAULT_ECHO_PORT,
      .serverAddress = nullptr,
      .serverPort = DEFAULT_SERVER_PORT
  };
  struct Interface *udp = openUdpInterface();

  /* The bound server port must not be openable a second time */
  ck_assert_ptr_null(init(Udp, &config));

  exchangeMessage(udp, 0);
  closeUdpInterface(udp);

  /* After deinit and close callback processing the port is free again */
  udp = openUdpInterface();
  exchangeMessage(udp, 1);
  closeUdpInterface(udp);
}
END_TEST
/*----------------------------------------------------------------------------*/
START_TEST(testWriteReadEcho)
{
  struct Interface * const udp = openUdpInterface();

  for (unsigned int iteration = 0; iteration < MAX_ITERATIONS; ++iteration)
    exchangeMessage(udp, iteration);

  closeUdpInterface(udp);
}
END_TEST
/*----------------------------------------------------------------------------*/
int main(int, char *[])
{
  Suite * const suite = suite_create("Udp");
  TCase * const testcase = tcase_create("Core");

  tcase_add_test(testcase, testCallbackNotification);
  tcase_add_test(testcase, testInterfaceParameters);
  tcase_add_test(testcase, testInvalidConfig);
  tcase_add_test(testcase, testOversizedWrite);
  tcase_add_test(testcase, testPortConflict);
  tcase_add_test(testcase, testWriteReadEcho);
  suite_add_tcase(suite, testcase);

  SRunner * const runner = srunner_create(suite);

  srunner_run_all(runner, CK_NORMAL);
  const int failed = srunner_ntests_failed(runner);
  srunner_free(runner);

  return failed > 0 ? EXIT_FAILURE : EXIT_SUCCESS;
}
