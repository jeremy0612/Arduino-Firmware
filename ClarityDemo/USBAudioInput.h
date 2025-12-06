#pragma once

#include "Arduino.h"
#include "USB/PluggableUSB.h"

#pragma pack(1)

struct InterfaceDescriptorAlternate: public InterfaceDescriptor {
  InterfaceDescriptorAlternate(uint8_t n, uint8_t alternate, uint8_t n_endpoints, uint8_t interface_class, uint8_t interface_subclass, uint8_t protocol):
    InterfaceDescriptor{9, 4, n, alternate, n_endpoints, interface_class, interface_subclass,  protocol, 0} {}
};

struct USBAudioInput_ACInterfaceDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint16_t bcdADC;
  uint16_t wTotalLength;
  uint8_t bInCollection;
  uint8_t baInterfaceNr1;

  USBAudioInput_ACInterfaceDescriptor(uint16_t total_length, uint8_t streaming_interface):
    bLength(9),
    bDescriptorType(0x24),    // CLASS_SPECIFIC_INTERFACE
    bDescriptorSubtype(0x01), // HEADER
    bcdADC(0x0100),           // Audio class version 1.0
    wTotalLength(total_length),
    bInCollection(1),
    baInterfaceNr1(streaming_interface) {}
};

struct USBAudioInput_ACInputTerminalDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint8_t bTerminalID;
  uint16_t wTerminalType;
  uint8_t bAssocTerminal;
  uint8_t bNrChannels;
  uint16_t wChannelConfig;
  uint8_t iChannelNames;
  uint8_t iTerminal;

  USBAudioInput_ACInputTerminalDescriptor(uint8_t terminal_id, uint16_t type, uint8_t n_channels, uint16_t channel_config):
    bLength(12),
    bDescriptorType(0x24),    // CLASS_SPECIFIC_INTERFACE
    bDescriptorSubtype(0x02), // INPUT_TERMINAL
    bTerminalID(terminal_id),
    wTerminalType(type),
    bAssocTerminal(0),
    bNrChannels(n_channels),
    wChannelConfig(channel_config),
    iChannelNames(0),
    iTerminal(0) {}
};

struct USBAudioInput_ACOutputTerminalDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint8_t bTerminalID;
  uint16_t wTerminalType;
  uint8_t bAssocTerminal;
  uint8_t bSourceID;
  uint8_t iTerminal;

  USBAudioInput_ACOutputTerminalDescriptor(uint8_t terminal_id, uint16_t type, uint8_t source):
    bLength(9),
    bDescriptorType(0x24),    // CLASS_SPECIFIC_INTERFACE
    bDescriptorSubtype(0x03), // OUTPUT_TERMINAL
    bTerminalID(terminal_id),
    wTerminalType(type),
    bAssocTerminal(0),
    bSourceID(source),
    iTerminal(0) {}
};

struct USBAudioInput_ASInterfaceDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint8_t bTerminalLink;
  uint8_t bDelay;
  uint16_t wFormatTag;

  USBAudioInput_ASInterfaceDescriptor(uint8_t terminal_link, uint8_t delay, uint16_t format):
    bLength(7),
    bDescriptorType(0x24),    // CLASS_SPECIFIC_INTERFACE
    bDescriptorSubtype(0x01), // AUDIO_STREAMING_GENERAL
    bTerminalLink(terminal_link),
    bDelay(delay),
    wFormatTag(format) {}
};

struct USBAudioInput_ASType1FormatDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint8_t bFormatType;
  uint8_t bNrChannels;
  uint8_t bSubframeSize;
  uint8_t bBitResolution;
  uint8_t bSamFreqType;
  uint32_t tSamFreq:24;

  USBAudioInput_ASType1FormatDescriptor(uint8_t n_channels, uint8_t subframe_size, uint8_t bit_resolution, uint32_t sample_frequency):
    bLength(11),
    bDescriptorType(0x24),    // CLASS_SPECIFIC_INTERFACE
    bDescriptorSubtype(0x02), // FORMAT_TYPE
    bFormatType(0x01),        // TYPE_I
    bNrChannels(n_channels),
    bSubframeSize(subframe_size),
    bBitResolution(bit_resolution),
    bSamFreqType(1),
    tSamFreq(sample_frequency) {}
};

struct USBAudioInput_ASIsocEndpointDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bEndpointAddress;
  uint8_t bmAttributes;
  uint16_t wMaxPacketSize;
  uint8_t bInterval;
  uint8_t bRefresh;
  uint8_t bSynchAddress;

  USBAudioInput_ASIsocEndpointDescriptor(uint8_t addr, uint16_t max_packet_size):
    bLength(9),
    bDescriptorType(0x05), // ENDPOINT
    bEndpointAddress(addr),
    bmAttributes(0x05),    // Asynchronous
    wMaxPacketSize(max_packet_size),
    bInterval(4),
    bRefresh(0),
    bSynchAddress(0) {}
};

struct USBAudioInput_ASCSIsocEndpointDescriptor {
  uint8_t bLength;
  uint8_t bDescriptorType;
  uint8_t bDescriptorSubtype;
  uint8_t bmAttributes;
  uint8_t bLockDelayUnits;
  uint16_t wLockDelay;

  USBAudioInput_ASCSIsocEndpointDescriptor():
    bLength(7),
    bDescriptorType(0x25),    // CLASS_SPECIFIC_ENDPOINT
    bDescriptorSubtype(0x01), // ENDPOINT_GENERAL
    bmAttributes(0),
    bLockDelayUnits(2),       // Decoded samples
    wLockDelay(0) {}
};

struct USBAudioInputDescriptor {
  IADDescriptor iad;

  InterfaceDescriptor ACInterface;
  USBAudioInput_ACInterfaceDescriptor ACInterfaceDescriptor;
  USBAudioInput_ACInputTerminalDescriptor ACInputTerminalDescriptor;
  USBAudioInput_ACOutputTerminalDescriptor ACOutputTerminalDescriptor;

  InterfaceDescriptorAlternate ASInterface_No_EP;
  InterfaceDescriptorAlternate ASInterface;
  USBAudioInput_ASInterfaceDescriptor ASInterfaceDescriptor;
  USBAudioInput_ASType1FormatDescriptor ASType1FormatDescriptor;
  USBAudioInput_ASIsocEndpointDescriptor ASIsocEndpointDescriptor;
  USBAudioInput_ASCSIsocEndpointDescriptor ASCSIsocEndpointDescriptor;
};

class USBAudioInput_: public PluggableUSBModule {
public:
  USBAudioInput_();

  uint32_t canWrite();
  uint32_t write(void *buf, uint32_t size);
  
  // Debugging helpers - expose protected members
  uint8_t getEndpoint() { return pluggedEndpoint & 0x7F; }

protected:
  virtual bool setup(USBSetup &setup) override;
  virtual int getInterface(uint8_t *interfaceCount) override;
  virtual int getDescriptor(USBSetup &setup) override;
  virtual uint8_t getShortName(char *name) override;

private:
  uint8_t audio_control_interface;
  uint8_t audio_stream_interface;

  uint32_t endpoint_type;
};

extern USBAudioInput_ USBAudioInput;

