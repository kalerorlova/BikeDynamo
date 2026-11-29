/*
 * bluenrg_conn.c
 *
 *  Created on: Nov 27, 2026
 *      Author: Lera
 */
/*
#include "bluenrg_conn.h"

#include "hci.h"
#include "hci_le.h"
#include "hci_tl.h"
#include "link_layer.h"

#include "compiler.h"
#include "bluenrg_utils.h"
//#include "stm32f4xx_nucleo.h"
#include "bluenrg_gap.h"
#include "bluenrg_gap_aci.h"
#include "bluenrg_gatt_aci.h"
#include "bluenrg_hal_aci.h"
#include "sm.h"
//#include "stm32f4xx_hal_tim.h"

#define BLE_LOG(...)  do { if (BLE_LOG_ENABLE) printf(__VA_ARGS__); } while (0)

// user_notify state machine variables
static uint16_t ble_ackNum;
static bool ble_evtConnected;					// phone connected
static bool ble_evtDisconnected;				// phone disconnected
static bool ble_evtAck;							// phone sent Ack
static uint8_t ble_evtAckData[ble_ACKLEN];		// ackData
static uint8_t ble_evtAckMesLen;				// actual message from ackData
static bool ble_uplink;							// phone is uplinked rn
static uint8_t ble_hConn;						// ID of the current connection

// X-NUCLEO-IDB05A2
static uint8_t bnrg_expansion_board = IDB05A2;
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
		evt_disconn_complete* evDC = (void*)evDC->data;
		ble_uplink = false;
		ble_evtDisconnected = true;
		BLE_LOG("BLE: disconnected, reason 0x%02X\n", evDC->reason);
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
				ble_evtConnected = true;
				BLE_LOG("BLE: connected, handle 0x%04X\n", ble_hConn);
			}
			else {
				BLE_LOG("BLE: connection attempt failed, status 0x%02X\n", cc->status);
			}
		}
		break;
	case EVT_VENDOR:
		evt_blue_aci* blue_evt = (void*)event_pckt->data;
		if (blue_evt->ecode == EVT_BLUE_GATT_READ_PERMIT_REQ) {
			evt_gatt_attr_modified_IDB05A2* am = (void*)blue_evt->data;
			if (am->attr_handle == (uint16_t) (ble_ackVal + 1)) {
				ble_evtAckMesLen = (am->data_length < BLE_ACKLEN) ?
						am->data_length : BLE_ACKLEN;
				memcpy(ble_evtAckData, am->att_data, ble_AckMesLen);
				ble_evtAck = true;
			}
		}
		break;
	}
}



// Init the BLE stack
int bleInit(void) {
	const char* name = "BikeOdometer";

	// handles of the built-in GAP service (how devices find each other)
	uint16_t hGapService, hDevName, hAppearanceChar;
	uint8_t hwVersion = 0;			// radio hardware version
	uint16_t fwVersion = 0;			// radio firmware version
	int ret;

	hci_init(user_notify, NULL);	// set event callback
	if (getBlueNRGVersion(&hwVersion, &fwVersion)) {
		BLE_LOG("BLE: Radio chip connection failed");
		return 1;
	}
	BLE_LOG("HW: %d\n FW: %04X\n", hwVersion, fwVersion);
	hci_reset;
	HAL_Delay(100);

	// look for this address in nRF connect
	ret = aci_hal_read_config_data(CONFIG_DATA_RANDOM_ADDRESS, 6, &bdaddr_len_out, bdaddr);
	if (ret) BLE_LOG("BLE: Read static random address failed\n");
	else BLE_LOG("BLE: address %02X:%02X:%02X:%02X:%02X:%02X\n", // MSB first
                addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);

	// GATT init
	ret = aci_gatt_init();
	if (ret) {
		BLE_LOG("BLE: Gatt init failed\n");
		return 1;
	}

	// GAP init
	if (bnrg_expansion_board == IDB05A2) {
		ret = aci_gap_init_IDB05A2(GAP_PERIPHERAL_ROLE_IDB05A2, 0, sizeof(name) - 1,
				&hGapService, &hDevName, &hAppearanceChar);
	}
	if (ret) {
		BLE_LOG("BLE: Gap init failed\n");
		return 1;
	}

	// Rename device for visibility in nRF
	ret = aci_gatt_update_char_value(gap_serv, hdevName, 0, sizeof(name) - 1, hDevName);
	if (ret) BLE_LOG("BLE: Device rename failed\n");

	// Register service
	ret = aci_gatt_add_serv(UUID_TYPE_128, SERV_UUID, PRIMARY_SERVICE, 7, &s_serv);
	if (ret) {
		BLE_LOG("BLE: Add service failed");
		return 1;
	}

	// Add the string characteristic to read ("Hello world)
	ret = aci_gatt_add_char(s_serv, UUID_TYPE_128, SNAPSHOT_UUID, BLE_SNAPSHOT_LEN,
				CHAR_PROP_READ, ATTR_PERMISSION_NONE,
				GATT_DONT_NOTIFY_EVENTS, 16, 0, &s_snap_char);
	if (ret) {
		BLE_LOG("BLE: Add snapshot characteristic failed");
		return 1;
	}

	// Add the ack characteristic to read
	ret = aci_gatt_add_char(s_serv, UUID_TYPE_128, ACK_UUID, BLE_RECORD_ID_LEN,
	                          CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP, ATTR_PERMISSION_NONE,
	                          GATT_NOTIFY_ATTRIBUTE_WRITE, 16, 1, &s_ack_char);
	if (ret) {
		BLE_LOG("BLE: Add ack characteristics failed");
		return 1;
	}

	ret = aci_hal_set_tx_power_level(1,BLE_TX_POWER_LEVEL);
	s_next_du = now_ms() + BLE_FIRST_DELAY_MS;
	s_state = BLE_ST_IDLE;
	BLE_LOG("BLE: ready, first opportunity in %lu ms, then every %lu ms, window %lu ms\n",
			(unsigned long)BLE_FIRST_DELAY_MS, (unsigned long)BLE_SYNC_PERIOD_MS,
			(unsigned long)BLE_SYNC_WINDOW_MS);
	return 0;
}
*/



















