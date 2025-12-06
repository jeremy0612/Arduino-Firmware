#include "USBAudioInput.h"
#include "sam.h"  // Includes UOTGHS definitions
#include "USB/USBAPI.h"  // For USBD_Send and USB constants
#include "USB/USBCore.h"  // For SET_INTERFACE, GET_INTERFACE constants

USBAudioInput_ USBAudioInput;

// Track streaming state - make accessible for debugging
uint8_t streaming_alternate_setting = 0;

// FIFO pointer tracking (like library uses ul_send_fifo_ptr)
// For isochronous endpoints, we reset to 0 for each packet
static volatile uint32_t send_fifo_ptr[10] = {0};

bool USBAudioInput_::setup(USBSetup &setup) {
  // Handle SET_INTERFACE request for Audio Streaming interface
  // bmRequestType = 0x01 (OUT, Standard, Interface)
  // bRequest = 0x0B (SET_INTERFACE)
  if ((setup.bmRequestType & (REQUEST_TYPE | REQUEST_RECIPIENT)) == (REQUEST_STANDARD | REQUEST_INTERFACE)) {
    if (setup.bRequest == SET_INTERFACE) {
      // Handle SET_INTERFACE for audio streaming interface
      // Some hosts might use interface number, some might use interface + 1
      if (setup.wIndex == audio_stream_interface || setup.wIndex == (audio_stream_interface - 1)) {
        streaming_alternate_setting = setup.wValueL;
        return true;  // Handled
      }
    } 
    // Handle GET_INTERFACE request
    // bmRequestType = 0x81 (IN, Standard, Interface)  
    // bRequest = 0x0A (GET_INTERFACE)
    else if (setup.bRequest == GET_INTERFACE) {
      if (setup.wIndex == audio_stream_interface || setup.wIndex == (audio_stream_interface - 1)) {
        // Return current alternate setting via control transfer
        USBD_SendControl(0, &streaming_alternate_setting, 1);
        return true;  // Handled
      }
    }
  }
  
  return false;  // Not handled - let USB stack handle it
}

int USBAudioInput_::getDescriptor(USBSetup &setup) {
  (void)setup;
  return 0;
}

uint8_t USBAudioInput_::getShortName(char *name) {
  memcpy(name, "AudioIn", 7);
  return 7;
}

int USBAudioInput_::getInterface(uint8_t *interfaceCount) {
  // Uses 2 interfaces
  *interfaceCount += 2;

  // Send descriptor - configured for INPUT (microphone)
  USBAudioInputDescriptor descriptor = {
    // Interface association
    D_IAD(audio_control_interface, 2, 1 /* AUDIO */, 1 /* AUDIO_CONTROL */, 0),

    // AudioControl interface
    D_INTERFACE(audio_control_interface, 0, 1 /* AUDIO */, 1 /* AUDIO_CONTROL */, 0),
    USBAudioInput_ACInterfaceDescriptor(sizeof(USBAudioInput_ACInterfaceDescriptor) + sizeof(USBAudioInput_ACInputTerminalDescriptor) + sizeof(USBAudioInput_ACOutputTerminalDescriptor), audio_stream_interface),
    // Input Terminal: Microphone (0x201)
    USBAudioInput_ACInputTerminalDescriptor(1, 0x201 /* MICROPHONE */, 1, 0),
    // Output Terminal: USB Stream (0x101) - this is the USB endpoint
    USBAudioInput_ACOutputTerminalDescriptor(2, 0x101 /* USB Stream */, 1),

    // AudioStream interface
    InterfaceDescriptorAlternate(audio_stream_interface, 0, 0, 1 /* AUDIO */, 2 /* AUDIO_STREAMING */, 0),
    InterfaceDescriptorAlternate(audio_stream_interface, 1, 1, 1 /* AUDIO */, 2 /* AUDIO_STREAMING */, 0),
    // Terminal Link: Link to Output Terminal (ID 2) for input device
    USBAudioInput_ASInterfaceDescriptor(2, 0, 0x0001 /* PCM Format */),
    // Format: 48kHz, 16-bit, mono (1 channel, 2 bytes per sample)
    USBAudioInput_ASType1FormatDescriptor(1, 2, 16, 48000),
    // Endpoint: IN direction (device to host) - 0x80 sets IN bit, 512 byte packets
    USBAudioInput_ASIsocEndpointDescriptor(pluggedEndpoint | 0x80, 512),
    USBAudioInput_ASCSIsocEndpointDescriptor()
  };

  return USBD_SendControl(0, &descriptor, sizeof(descriptor));
}

uint32_t USBAudioInput_::canWrite() {
  uint8_t ep = pluggedEndpoint & 0x7F;
  if (ep >= 10) {
    return 0;  // Invalid endpoint
  }
  
  // For isochronous IN endpoints, check if endpoint is ready to accept data
  // Some hosts start polling immediately, so we allow writes even if SET_INTERFACE
  // hasn't been received yet (streaming_alternate_setting might be 0 initially)
  // Check if endpoint is ready to accept data (TXINI flag set)
  if (UOTGHS->UOTGHS_DEVEPTISR[ep] & UOTGHS_DEVEPTISR_TXINI) {
    return 512;  // Max packet size for isochronous endpoint
  }
  
  return 0;  // Endpoint not ready
}

// Replicate library's FIFO access macro exactly
// From uotghs_device.h: udd_get_endpoint_fifo_access8()
// UOTGHS_RAM_ADDR is defined in sam3x8e.h (included via sam.h)
// Use the constant directly - it's 0x20180000 for SAM3X8E
#define UOTGHS_RAM_ADDR_FIFO (0x20180000UL)
#define get_endpoint_fifo_access8(ep) \
    (((volatile uint8_t (*)[0x8000])UOTGHS_RAM_ADDR_FIFO)[(ep)])

uint32_t USBAudioInput_::write(void *buf, uint32_t size) {
  if (buf == NULL || size == 0) {
    return 0;
  }
  
  // Allow writes even if SET_INTERFACE hasn't been received yet
  // Some hosts start polling immediately after enumeration
  
  // Get endpoint number (remove direction bit)
  uint8_t ep = pluggedEndpoint & 0x7F;
  
  if (ep >= 10) {
    return 0;  // Invalid endpoint number
  }
  
  // Limit size to maximum packet size for isochronous endpoint
  if (size > 512) size = 512;
  
  // ========================================================================
  // EXACT REPLICATION of UDD_Send() pattern from uotghs_device.c (lines 212-250)
  // ========================================================================
  
  // Check if endpoint is ready (TXINI flag set)
  // Library uses blocking wait: while(!TXINI) {}
  // We use non-blocking check for real-time audio streaming
  if (!(UOTGHS->UOTGHS_DEVEPTISR[ep] & UOTGHS_DEVEPTISR_TXINI)) {
    return 0;  // Endpoint not ready - return immediately (non-blocking)
  }
  
  // Get FIFO pointer using library's exact macro pattern
  // This creates a pointer to the 32KB FIFO buffer for this endpoint
  // Match library: uint8_t *ptr_dest = (uint8_t *) &udd_get_endpoint_fifo_access8(ep);
  volatile uint8_t *ptr_dest = (volatile uint8_t *)&get_endpoint_fifo_access8(ep);
  const uint8_t *ptr_src = (const uint8_t *)buf;
  
  // For non-EP0 endpoints (isochronous), reset FIFO pointer to 0 for each packet
  // This matches library line 229: ul_send_fifo_ptr[ep] = 0;
  send_fifo_ptr[ep] = 0;
  
  // Write data to FIFO starting from offset 0
  // Matches library pattern: ptr_dest += ul_send_fifo_ptr[ep]; then write
  uint32_t i;
  for (i = 0, ptr_dest += send_fifo_ptr[ep]; i < size; ++i) {
    *ptr_dest++ = *ptr_src++;
  }
  
  // Update FIFO pointer (matches library line 234)
  send_fifo_ptr[ep] += i;
  
  // Clear TXINI interrupt flag (matches library line 246)
  // This tells hardware that data is ready to transmit
  UOTGHS->UOTGHS_DEVEPTICR[ep] = UOTGHS_DEVEPTICR_TXINIC;
  
  // Clear FIFOCON flag (matches library line 247)
  // This allows the next transfer to proceed
  UOTGHS->UOTGHS_DEVEPTIDR[ep] = UOTGHS_DEVEPTIDR_FIFOCONC;
  
  // For isochronous endpoints:
  // - Hardware automatically handles transfer timing based on USB frame intervals
  // - Byte count is determined by amount written to FIFO
  // - Transmission occurs automatically when host polls the endpoint
  
  return size;
}

USBAudioInput_::USBAudioInput_():
  PluggableUSBModule(1, 2, &endpoint_type) {

  // Configure endpoint for isochronous IN (device to host)
  // Use UOTGHS_DEVEPTCFG_EPDIR_IN constant (not just the bit mask)
  endpoint_type = UOTGHS_DEVEPTCFG_EPSIZE_512_BYTE |
                  UOTGHS_DEVEPTCFG_EPTYPE_ISO |
                  UOTGHS_DEVEPTCFG_EPBK_1_BANK |
                  UOTGHS_DEVEPTCFG_NBTRANS_1_TRANS |
                  UOTGHS_DEVEPTCFG_ALLOC |
                  UOTGHS_DEVEPTCFG_EPDIR_IN;  // IN direction - use constant value

  PluggableUSB().plug(this);

  audio_control_interface = pluggedInterface;
  audio_stream_interface = pluggedInterface + 1;
}
