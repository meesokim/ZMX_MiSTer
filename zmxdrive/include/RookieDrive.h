//-----------------------------------------------------------------------------------------------
// Raspberry Pi MSX Pack
//-----------------------------------------------------------------------------------------------
// RookieDrive - RookieDrive Emulator
//-----------------------------------------------------------------------------------------------

#define MASS_STORAGE 0x08
#define USB_DEVICE_DESCRIPTOR_TYPE 1
#define USB_CONFIGURATION_DESCRIPTOR_TYPE 2
typedef unsigned char UCHAR;
typedef unsigned short USHORT;
typedef struct _USB_DEVICE_DESCRIPTOR {
  UCHAR  bLength;
  UCHAR  bDescriptorType;
  USHORT bcdUSB;
  UCHAR  bDeviceClass;
  UCHAR  bDeviceSubClass;
  UCHAR  bDeviceProtocol;
  UCHAR  bMaxPacketSize0;
  USHORT idVendor;
  USHORT idProduct;
  USHORT bcdDevice;
  UCHAR  iManufacturer;
  UCHAR  iProduct;
  UCHAR  iSerialNumber;
  UCHAR  bNumConfigurations;
} USB_DEVICE_DESCRIPTOR, *PUSB_DEVICE_DESCRIPTOR;

typedef struct _USB_CONFIGURATION_DESCRIPTOR {
  UCHAR  bLength;
  UCHAR  bDescriptorType;
  USHORT wTotalLength;
  UCHAR  bNumInterfaces;
  UCHAR  bConfigurationValue;
  UCHAR  iConfiguration;
  UCHAR  bmAttributes;
  UCHAR  MaxPower;
} USB_CONFIGURATION_DESCRIPTOR, *PUSB_CONFIGURATION_DESCRIPTOR;

typedef struct _USB_INTERFACE_DESCRIPTOR {
  UCHAR bLength;
  UCHAR bDescriptorType;
  UCHAR bInterfaceNumber;
  UCHAR bAlternateSetting;
  UCHAR bNumEndpoints;
  UCHAR bInterfaceClass;
  UCHAR bInterfaceSubClass;
  UCHAR bInterfaceProtocol;
  UCHAR iInterface;
} USB_INTERFACE_DESCRIPTOR, *PUSB_INTERFACE_DESCRIPTOR;

typedef struct _USB_ENDPOINT_DESCRIPTOR {
  UCHAR  bLength;
  UCHAR  bDescriptorType;
  UCHAR  bEndpointAddress;
  UCHAR  bmAttributes;
  USHORT wMaxPacketSize;
  UCHAR  bInterval;
} USB_ENDPOINT_DESCRIPTOR, *PUSB_ENDPOINT_DESCRIPTOR;

class RookieDrive : public MapperAscii16k {
	enum CH_CMD {
		CH_CMD_RESET_ALL = 0x5,
		CH_CMD_CHECK_EXIST= 0x6,
		CH_CMD_SET_RETRY= 0xB,
		CH_CMD_DELAY_100US= 0xF,
		CH_CMD_SET_USB_ADDR= 0x13,
		CH_CMD_SET_USB_MODE= 0x15,
		CH_CMD_TEST_CONNECT= 0x16,
		CH_CMD_ABORT_NAK= 0x17,
		CH_CMD_GET_STATUS= 0x22,
		CH_CMD_RD_USB_DATA0= 0x27,
		CH_CMD_WR_HOST_DATA= 0x2C,
		CH_CMD_SET_ADDRESS= 0x45,
		CH_CMD_GET_DESCR= 0x46,
		CH_CMD_SET_CONFIG= 0x49,
		CH_CMD_ISSUE_TKN_X= 0x4E	
	};
	enum CH_ST {
		CH_ST_INT_SUCCESS = 0x14,
		CH_ST_INT_CONNECT = 0x15,
		CH_ST_INT_DISCONNECT = 0x16,
		CH_ST_INT_BUF_OVER = 0x17,
		CH_ST_INT_USB_READY = 0x18,
		CH_ST_RET_SUCCESS = 0x51,
		CH_ST_RET_ABORT = 0x5F
	};

	enum CH_PORT {
		CH_COMMAND_PORT = 0x21,
		CH_DATA_PORT = 0x20
	};
	USB_DEVICE_DESCRIPTOR dev_desc; // = {0,0,1,0,1,0,0,0x44,0x06,0x01,0,};
	USB_CONFIGURATION_DESCRIPTOR conf_desc;
	USB_ENDPOINT_DESCRIPTOR ep_desc;
	USB_INTERFACE_DESCRIPTOR if_desc;
	const char *CMD_STR[0xff];
	uint8_t data, cmd, usb_addr, hw_addr, usbmode, retry, rdata[256];
	int rcount, wcount, rdata_cnt = 0, wlen;
public:
	RookieDrive(uint8_t *ROM, int size) : MapperAscii16k(ROM, size)
	{
		setOutputPort(CH_COMMAND_PORT);
		setOutputPort(CH_DATA_PORT);
		setInputPort(CH_DATA_PORT);
		setInputPort(CH_COMMAND_PORT);
		dev_desc.bLength = sizeof(dev_desc);
		dev_desc.bDescriptorType = USB_DEVICE_DESCRIPTOR_TYPE;
		dev_desc.bDeviceClass = MASS_STORAGE;
		dev_desc.bMaxPacketSize0 = 255;
		dev_desc.idVendor = 0x644;
		dev_desc.idProduct = 0x001;
		conf_desc.bLength = sizeof(conf_desc);
		conf_desc.bDescriptorType = USB_CONFIGURATION_DESCRIPTOR_TYPE;
		conf_desc.bNumInterfaces = 1;
		if_desc.bLength = sizeof(if_desc);
		if_desc.bDescriptorType = 2;
		if_desc.bInterfaceNumber = 1;
		if_desc.bNumEndpoints = 1;
		if_desc.bAlternateSetting = 0;
		ep_desc.bLength = sizeof(ep_desc);
		ep_desc.bmAttributes = 2;
		ep_desc.bDescriptorType = 2;
		ep_desc.bEndpointAddress = 10;
		ep_desc.wMaxPacketSize = 256;
		CMD_STR[CH_CMD_RESET_ALL] = "CH_CMD_RESET_ALL";
		CMD_STR[CH_CMD_CHECK_EXIST] = "CH_CMD_CHECK_EXIST";
		CMD_STR[CH_CMD_SET_RETRY] = "CH_CMD_SET_RETRY";
		CMD_STR[CH_CMD_DELAY_100US] = "CH_CMD_DELAY_100US";
		CMD_STR[CH_CMD_SET_USB_ADDR] = "CH_CMD_SET_USB_ADDR";
		CMD_STR[CH_CMD_SET_USB_MODE] = "CH_CMD_SET_USB_MODE";
		CMD_STR[CH_CMD_TEST_CONNECT] = "CH_CMD_TEST_CONNECT";
		CMD_STR[CH_CMD_ABORT_NAK] = "CH_CMD_ABORT_NAK";
		CMD_STR[CH_CMD_GET_STATUS] = "CH_CMD_GET_STATUS";
		CMD_STR[CH_CMD_RD_USB_DATA0] = "CH_CMD_RD_USB_DATA0";
		CMD_STR[CH_CMD_WR_HOST_DATA] = "CH_CMD_WR_HOST_DATA";
		CMD_STR[CH_CMD_SET_ADDRESS] = "CH_CMD_SET_ADDRESS";
		CMD_STR[CH_CMD_GET_DESCR] = "CH_CMD_GET_DESCR";
		CMD_STR[CH_CMD_SET_CONFIG] = "CH_CMD_SET_CONFIG";
		CMD_STR[CH_CMD_ISSUE_TKN_X] = "CH_CMD_ISSUE_TKN_X";
	}
	uint8_t getInputByte() override
	{
		uint8_t resp = 0;
		if (port == CH_COMMAND_PORT)
		{
			return 0;
		}
		rcount++;
		switch(cmd)
		{
			case CH_CMD_RESET_ALL:
				resp = 0;
				break;
			case CH_CMD_CHECK_EXIST:
				if (rcount == 1)
					resp = ~data;
				break;
			case CH_CMD_SET_RETRY:
			case CH_CMD_DELAY_100US:
				resp = 1;
				break;
			case CH_CMD_SET_USB_ADDR:
			case CH_CMD_SET_USB_MODE:
				resp = CH_ST_RET_SUCCESS;
				break;
			case CH_CMD_TEST_CONNECT:
				resp = CH_ST_INT_USB_READY;
				break;
			case CH_CMD_ABORT_NAK:
			case CH_CMD_GET_STATUS:
				resp = CH_ST_RET_SUCCESS;
				break;
			case CH_CMD_RD_USB_DATA0:
				if (rcount == 1)
					resp = rdata_cnt;
				else
					resp = rdata[rcount-2];
				break;
			case CH_CMD_WR_HOST_DATA:
			case CH_CMD_SET_ADDRESS:
			case CH_CMD_GET_DESCR:
			case CH_CMD_SET_CONFIG:
			case CH_CMD_ISSUE_TKN_X:
			default:
				break;
		}
		// if (cmd != CH_CMD_DELAY_100US)
			// printf("CH_DATA(r):%02x\n", resp);
		return resp;
	}
	void setIoByte(uint8_t port, uint8_t value) override
	{
		if (port == CH_COMMAND_PORT)
		{
			cmd = value;
			rcount = wcount = 0;
			if (cmd != CH_CMD_DELAY_100US)
				printf("CH_CMD:%s\n", CMD_STR[value]);
			switch(cmd)
			{
				case CH_CMD_RD_USB_DATA0:
					return;
			}
			return;
		}
		else 
		{
			wcount++;
			// if (cmd != CH_CMD_DELAY_100US)
				// printf("CH_DATA(w):%02x\n", value);
			switch (cmd)
			{
				case CH_CMD_RESET_ALL:
				case CH_CMD_CHECK_EXIST:
					data = value;
					return;
				case CH_CMD_SET_RETRY:
					if (wcount == 1)
						data = value;
					else if (wcount == 2)
						retry = value & 0x3f;
					return;
				case CH_CMD_SET_USB_ADDR:
					usb_addr = value;
					return;
				case CH_CMD_SET_USB_MODE:
					usbmode = value;
					return;
				case CH_CMD_TEST_CONNECT:
					return;
				case CH_CMD_ABORT_NAK:
					return;
				case CH_CMD_GET_STATUS:
					return;
				case CH_CMD_WR_HOST_DATA:
					wlen = value;
					return;
				case CH_CMD_SET_ADDRESS:
					hw_addr = data;
					return;
				case CH_CMD_GET_DESCR:
					if (value == 1)
						memcpy(rdata, (void*)&dev_desc, rdata_cnt = sizeof(dev_desc));
					else if (value == 2)
					{
						memcpy(rdata, (void*)&conf_desc, rdata_cnt = sizeof(conf_desc));
						memcpy(rdata+rdata_cnt, (void*)&if_desc, sizeof(if_desc));
						rdata_cnt += sizeof(if_desc);
						memcpy(rdata+rdata_cnt, (void*)&ep_desc, sizeof(ep_desc));
						rdata_cnt += sizeof(ep_desc);
					}
					return;
				case CH_CMD_SET_CONFIG:
				case CH_CMD_ISSUE_TKN_X:	
				default:
					return;
			}
		}
	}	
};