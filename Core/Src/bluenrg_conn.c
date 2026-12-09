/*
 * bluenrg_conn.c
 *
 *  Created on: Nov 27, 2026
 *      Author: Lera
 */

#include "bluenrg_conn.h"

#include "hci.h"
#include "hci_le.h"
#include "hci_tl.h"
#include "hci_const.h"
#include "link_layer.h"

#include "compiler.h"
#include "bluenrg_utils.h"
//#include "stm32f4xx_nucleo.h"
#include "bluenrg_gap.h"
#include "bluenrg_aci.h"
#include "bluenrg_gap_aci.h"
#include "bluenrg_gatt_aci.h"
#include "bluenrg_gatt_server.h"
#include "bluenrg_hal_aci.h"
#include "sm.h"
#include "stdbool.h"
#include "journal.h"
#include <stdio.h>
#include "app.h"
//#include "stm32f4xx_hal_tim.h"

#define BLE_LOG_ENABLE		1U
#define BLE_ADV_INT_MIN		0x00A0		// 100ms  (x0.625)
#define BLE_ADV_INT_MAX		0x0320		// 500ms``(x0.625)
#define BLE_TX_POWER_LEVEL	4U			// Radio power in Db, configurable

#define BLE_TIMEOUT			5000U

#define UUID_BASE(x) {0xd1,0x18,0x5a,0x9b,0x92,0xe0,0x55,0x9a, 0x27,0x45,0x56,0xd3,(x),0xc5,0x85,0x22}
static const uint8_t SERV_UUID[16]     = UUID_BASE(0x91);
static const uint8_t SNAPSHOT_UUID[16] = UUID_BASE(0x92);
static const uint8_t ACK_UUID[16]      = UUID_BASE(0x93);
static uint16_t hGattserv, hGattJEntry;
static const char ADV_NAME[] = {AD_TYPE_COMPLETE_LOCAL_NAME,'B','i','k','e','O','d','o', 'm', 'e', 't', 'e', 'r'};
#define BLE_LOG(...)  do { if (BLE_LOG_ENABLE) printf(__VA_ARGS__); } while (0)

// user_notify state machine variables
static uint16_t ble_ackNum;
static bool ble_connected;					// phone connected (event confirmation)
static bool ble_disconnected;				// phone disconnected (event confirmation)
static bool ble_ack;							// phone sent Ack
static uint8_t ble_ackData[BLE_ACKLEN];		// ackData
static uint8_t ble_ackMesLen;				// actual message from ackData
static uint8_t chip_ackData[BLE_ACKLEN];			// chip generated ackData
static bool ble_uplink;							// phone is uplinked rn
static uint16_t ble_hConn;						// ID of the current connection

static uint32_t ble_advBegin;
static ble_state ble_st;
//static bool continueAdv = false;

// X-NUCLEO-IDB05A2
static uint8_t bdaddr[6];
static uint8_t bdaddr_len_out = 0;

// RADIO EVENTS

// Callback processing the ACI events (pData is an ACI packet)
// Inside this function every event is identified & parsed____________________________________________________
static void user_notify(void* pData) {
	hci_uart_pckt* hci_pckt = pData;		// obtain event packet
	if (hci_pckt->type != HCI_EVENT_PKT) return;
	hci_event_pckt* event_pckt = (hci_event_pckt*) hci_pckt->data;

	switch (event_pckt->evt) {
	case EVT_DISCONN_COMPLETE: {	// disconnect
		evt_disconn_complete* evDC = (void*)event_pckt->data;
		ble_uplink = false;
		ble_disconnected = true;
		//BLE_LOG("BLE: disconnected, reason 0x%02X\n", evDC->reason);
		ble_st = BLE_SLEEP;
		break;
	}
	case EVT_LE_META_EVENT:		// attempt connection
		evt_le_meta_event* evt = (void*)event_pckt->data;
		if (evt->subevent == EVT_LE_CONN_COMPLETE) {
			evt_le_connection_complete* cc = (void*)evt->data;
			//GAP_ConnectionComplete_CB(cc->peer_bdaddr, cc->handle);
			if (cc->status == 0) {
				ble_uplink = true;
				ble_hConn = cc->handle;
				ble_connected = true;
				//BLE_LOG("BLE: connected, handle 0x%04X\n", ble_hConn);
			}
			else {
				//BLE_LOG("BLE: connection attempt failed, status 0x%02X\n", cc->status);
			}
		}
		break;
	case EVT_VENDOR:
		evt_blue_aci* blue_evt = (void*)event_pckt->data;
		if (blue_evt->ecode == EVT_BLUE_GATT_ATTRIBUTE_MODIFIED) {
			evt_gatt_attr_modified_IDB05A1* am = (void*)blue_evt->data;
			if (am->attr_handle == (uint16_t) (ble_ackNum + 1)) {
				ble_ackMesLen = (am->data_length < BLE_ACKLEN) ?
						am->data_length : BLE_ACKLEN;
				memcpy(ble_ackData, am->att_data, ble_ackMesLen);
				ble_ack = true;
			}
		}
		break;
	}
}


// Init the BLE stack
int bleInit(void) {
	const char name[] = "BikeOdometer";

	// handles of the built-in GAP service (how devices find each other)
	uint16_t hGapService, hDevName, hAppearanceChar;
	uint8_t hwVersion = 0;			// radio hardware version
	uint16_t fwVersion = 0;			// radio firmware version
	int ret;

	hci_init(user_notify, NULL);	// set event callback
	if (getBlueNRGVersion(&hwVersion, &fwVersion)) {
		//BLE_LOG("BLE: Radio chip connection failed");
		return 1;
	}
	//BLE_LOG("HW: %d\n FW: %04X\n", hwVersion, fwVersion);
	hci_reset();
	HAL_Delay(100);

	// look for this address in nRF connect
	ret = aci_hal_read_config_data(CONFIG_DATA_RANDOM_ADDRESS, 6, &bdaddr_len_out, bdaddr);
	/*
	if (ret) BLE_LOG("BLE: Read static random address failed\n");
	else BLE_LOG("BLE: address %02X:%02X:%02X:%02X:%02X:%02X\n", // MSB first
                bdaddr[5], bdaddr[4], bdaddr[3], bdaddr[2], bdaddr[1], bdaddr[0]);
	*/
	// GATT init
	ret = aci_gatt_init();
	if (ret) {
		//BLE_LOG("BLE: Gatt init failed\n");
		return 1;
	}

	// GAP init
	ret = aci_gap_init_IDB05A1(GAP_PERIPHERAL_ROLE_IDB05A1, 0, sizeof(name) - 1,
				&hGapService, &hDevName, &hAppearanceChar);
	if (ret) {
		//BLE_LOG("BLE: Gap init failed\n");
		return 1;
	}

	// Rename device for visibility in nRF
	ret = aci_gatt_update_char_value(hGapService, hDevName, 0, sizeof(name) - 1, (uint8_t*) name);
	if (ret) //BLE_LOG("BLE: Device rename failed\n");

	// Register service
	ret = aci_gatt_add_serv(UUID_TYPE_128, SERV_UUID, PRIMARY_SERVICE, 7, &hGattserv);
	if (ret) {
		//BLE_LOG("BLE: Add service failed\n");
		return 1;
	}

	// Add the string characteristic to read ("Hello world)
	ret = aci_gatt_add_char(hGattserv, UUID_TYPE_128, SNAPSHOT_UUID, sizeof(journal_entry),
				CHAR_PROP_READ, ATTR_PERMISSION_NONE,
				GATT_DONT_NOTIFY_EVENTS, 16, 0, &hGattJEntry);
	if (ret) {
		//BLE_LOG("BLE: Add snapshot characteristic failed\n");
		return 1;
	}

	// Add the ack characteristic to read
	ret = aci_gatt_add_char(hGattserv, UUID_TYPE_128, ACK_UUID, BLE_ACKLEN,
	                          CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP, ATTR_PERMISSION_NONE,
	                          GATT_NOTIFY_ATTRIBUTE_WRITE, 16, 1, &ble_ackNum);
	if (ret) {
		//BLE_LOG("BLE: Add ack characteristics failed\n");
		return 1;
	}

	ret = aci_hal_set_tx_power_level(1,BLE_TX_POWER_LEVEL);
	ble_st = BLE_SLEEP;
	//BLE_LOG("BLE: init successful\n");
	return 0;
}

static void advertise() {
	//if (ble_uplink) {
		//continueAdv = false;
	//	return;
	//}
	journal_entry entry;
	if (!getJournal(&entry)) {
		//BLE_LOG("BLE: cannot get journal for advertising\n");
		return;
	}
	if (aci_gatt_update_char_value(hGattserv, hGattJEntry, 0, sizeof(journal_entry), (uint8_t*)&entry)) {
		//BLE_LOG("BLE: could not copy journal to the packet\n");
		return;
	}
	memcpy(chip_ackData, &entry.checksum, BLE_ACKLEN);
	ble_connected = false;
	ble_ack = false;

	int ret = aci_gap_set_discoverable(ADV_IND, BLE_ADV_INT_MIN, BLE_ADV_INT_MAX, STATIC_RANDOM_ADDR,
			NO_WHITE_LIST_USE, sizeof ADV_NAME, ADV_NAME, 0, NULL, 0, 0);
	if (ret) {
		//BLE_LOG("BLE: Cannot set the device as discoverable, err 0x%02X, st=%d\n", ret, ble_st);
		return;
	}
	//ble_advBegin = continueAdv ? ble_advBegin : HAL_GetTick();
	ble_advBegin = HAL_GetTick();
	ble_st = BLE_ADVERTISING;
}

static void disconnect(void) {
	aci_gap_terminate(ble_hConn, ERR_RMT_USR_TERM_CONN);
	ble_uplink = false;
	ble_st = BLE_SLEEP;
}

void setAdvertising(void) {
	advertise();
}

void bleProcess(void) {
	hci_user_evt_proc();

	switch (ble_st) {
	case BLE_SLEEP: {
		if (ble_connected) {
			ble_connected = false;
			aci_gap_terminate(ble_hConn, ERR_RMT_USR_TERM_CONN);
		}
		break;
	}
	case BLE_ADVERTISING: {
		if (ble_connected) {		// just received the connected event from user notify
			ble_connected = false;
			ble_st = BLE_CONNECTED;
		}
		else if (HAL_GetTick() - ble_advBegin >= BLE_TIMEOUT) {
			tBleStatus r = aci_gap_set_non_discoverable();
			//if (r) BLE_LOG("BLE: stop advertising failed, err 0x%02X\n", r);
			ble_st = BLE_SLEEP;
			//BLE_LOG("BLE: failed to connect to the phone\n");
		}
		break;
	}
	case BLE_CONNECTED: {
		if (ble_ack) {				// wait for the ACK
			ble_ack = false;
			if (memcmp(ble_ackData, chip_ackData, BLE_ACKLEN) == 0) {
				//BLE_LOG("BLE: received ACK from the phone\n");
				disconnect();
			}
			else {
				//BLE_LOG("BLE: sent data successfully, no correct ACK - waiting\n");
				//continueAdv = true;
				//advertise();
			}
		}
		else if (HAL_GetTick() - ble_advBegin >= BLE_TIMEOUT) {
			//BLE_LOG("BLE: waited for the worms\n");
			disconnect();
		}
		break;
	}
	}
}

void bleTerminate(void) {
	if (ble_st == BLE_ADVERTISING) {
		aci_gap_set_non_discoverable();
		ble_st = BLE_SLEEP;
	}
	else if (ble_st == BLE_CONNECTED) disconnect();
}

bool bleOn(void) {
	return (ble_st != BLE_SLEEP);
}














