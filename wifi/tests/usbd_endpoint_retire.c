/* Host test for the production endpoint detach and deferred retirement. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define IOP_IRX_IMPORTS_H
#include "../third_party/ps2sdk-usbd/endpoint.c"

static UsbdMemoryPool_t pool;
static UsbdHcED_t eds[TYPE_ISOCHRON + 1];
static TimerCallback retire;
static void *retire_arg;
static UsbdHcTD_t *freed;
UsbdMemoryPool_t *memPool = &pool;
UsbdConfig_t usbConfig;

int addTimerCallback(UsbdTimerCbStruct_t *timer, TimerCallback cb, void *arg, int delay)
{
	assert(timer == &((UsbdEndpoint_t *)arg)->m_timer && delay == 200);
	retire = cb;
	retire_arg = arg;
	return 0;
}

void freeTd(UsbdHcTD_t *td) { freed = td; }
void freeIsoTd(UsbdHcIsoTD_t *td) { (void)td; assert(0); }
void freeIoRequest(UsbdIoRequest_t *req) { (void)req; assert(0); }
UsbdEndpoint_t *allocEndpointForDevice(UsbdDevice_t *dev, u32 align) { (void)dev; (void)align; assert(0); return NULL; }
UsbdHcTD_t *allocTd(void) { assert(0); return NULL; }
UsbdHcIsoTD_t *allocIsoTd(void) { assert(0); return NULL; }
int cleanUpFunc(UsbdDevice_t *dev, UsbdEndpoint_t *ep) { (void)dev; (void)ep; assert(0); return -1; }

static void detach(int type, int low_speed, unsigned bandwidth_after)
{
	UsbdDevice_t device = {0};
	UsbdEndpoint_t endpoint = {0};
	UsbdHcED_t ed = {0};
	UsbdHcTD_t tail = {0};
	memset(&pool, 0, sizeof(pool));
	pool.m_hcEdBuf = eds;
	pool.m_interruptBandwidthSchedulingValues[0] = 160;
	eds[type].m_next = &ed;
	ed.m_hcArea.asu32 = low_speed ? HCED_SPEED : 0;
	ed.m_tdHead = ed.m_tdTail = &tail;
	endpoint.m_hcEd = &ed;
	endpoint.m_endpointType = type;
	endpoint.m_correspDevice = &device;
	endpoint.m_inTdQueue = NOTIN_QUEUE;
	endpoint.m_waitHigh = 1;
	endpoint.m_waitLow = 1;
	endpoint.m_packetSizeForScheduling = 20;
	device.m_endpointListStart = device.m_endpointListEnd = &endpoint;
	freed = NULL;
	assert(removeEndpointFromDevice(&device, &endpoint) == 0);
	assert(!endpoint.m_correspDevice && !device.m_endpointListStart && !eds[type].m_next);
	assert(!freed);
	retire(retire_arg);
	assert(freed == &tail && pool.m_freeEpListStart == &endpoint);
	assert(pool.m_interruptBandwidthSchedulingValues[0] == bandwidth_after);
}

int main(void)
{
	/* 0.4.54 (P-026): original PS2SDK semantics are kept - the retirement
	 * releases the endpoint's scheduling share for every type (a reused bulk or
	 * control endpoint can carry stale interrupt fields; 0.4.37 behaved so for
	 * weeks). Only the device pointer is no longer read after the device is gone:
	 * the speed comes from the endpoint's own OHCI descriptor. */
	detach(TYPE_BULK, 0, 140);
	detach(TYPE_CONTROL, 0, 140);
	detach(TYPE_BULK, 1, 0);
	detach(0, 0, 140);
	detach(0, 1, 0);
	puts("USBD_ENDPOINT_RETIRE_TEST PASS detached bulk, control, full-speed interrupt, low-speed interrupt; device pointer unused");
	return 0;
}
