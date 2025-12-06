#!/bin/bash

echo "========================================="
echo "USB Audio Microphone Verification Script"
echo "========================================="
echo ""

# Check 1: USB Device Detection
echo "1. Checking USB Device Detection..."
echo "-----------------------------------"
USB_DEVICE=$(system_profiler SPUSBDataType 2>/dev/null | grep -A 10 "AudioIn" | head -15)
if [ -n "$USB_DEVICE" ]; then
    echo "✅ USB Device Found:"
    echo "$USB_DEVICE"
    echo ""
else
    echo "❌ USB Device NOT Found"
    echo "   Serial Number 'AudioIn' not detected"
    echo ""
fi

# Check 2: Audio Sources (PulseAudio)
echo "2. Checking Audio Sources (PulseAudio)..."
echo "------------------------------------------"
AUDIO_SOURCES=$(pactl list sources 2>/dev/null | grep -A 15 -i "audioin\|arduino\|usb audio\|usb.*mic" | head -30)
if [ -n "$AUDIO_SOURCES" ]; then
    echo "✅ Audio Source Found:"
    echo "$AUDIO_SOURCES"
    echo ""
else
    echo "⏳ No USB Audio source found in PulseAudio yet"
    echo "   (This is normal if device just started streaming)"
    echo ""
fi

# Check 3: System Audio Devices (macOS)
echo "3. Checking System Audio Devices..."
echo "------------------------------------"
SYSTEM_AUDIO=$(system_profiler SPAudioDataType 2>/dev/null | grep -A 10 -i "audioin\|arduino\|usb.*input" | head -20)
if [ -n "$SYSTEM_AUDIO" ]; then
    echo "✅ System Audio Device Found:"
    echo "$SYSTEM_AUDIO"
    echo ""
else
    echo "⏳ No USB Audio device in System Audio yet"
    echo ""
fi

# Check 4: USB Audio Interface Classes
echo "4. Checking USB Audio Class Interfaces..."
echo "------------------------------------------"
USB_CLASS=$(ioreg -p IOUSB -l -w 0 2>/dev/null | grep -B 5 -A 30 "AudioIn" | grep -i "bInterfaceClass\|bInterfaceSubClass\|audio\|0x01\|0x02" | head -10)
if [ -n "$USB_CLASS" ]; then
    echo "✅ USB Audio Class Information:"
    echo "$USB_CLASS"
    echo ""
else
    echo "ℹ️  USB class information not found in ioreg"
    echo ""
fi

# Check 5: CoreAudio Devices
echo "5. Checking CoreAudio Devices..."
echo "---------------------------------"
CORE_AUDIO=$(system_profiler SPAudioDataType 2>/dev/null | grep -B 5 -A 15 -i "arduino\|usb\|audioin" | head -30)
if [ -n "$CORE_AUDIO" ]; then
    echo "✅ CoreAudio Device Found:"
    echo "$CORE_AUDIO"
    echo ""
else
    echo "⏳ No CoreAudio device found yet"
    echo ""
fi

# Summary
echo "========================================="
echo "SUMMARY"
echo "========================================="
USB_COUNT=$(system_profiler SPUSBDataType 2>/dev/null | grep -c "AudioIn" 2>/dev/null || echo "0")
if [ -z "$USB_COUNT" ]; then USB_COUNT=0; fi
AUDIO_COUNT=$(pactl list sources 2>/dev/null | grep -c -i "audioin\|arduino" 2>/dev/null || echo "0")
if [ -z "$AUDIO_COUNT" ]; then AUDIO_COUNT=0; fi

echo "USB Device with 'AudioIn': $USB_COUNT found"
echo "Audio Sources detected: $AUDIO_COUNT found"
echo ""

if [ "$USB_COUNT" -gt "0" ]; then
    echo "✅ USB Device is enumerating correctly"
    if [ "$AUDIO_COUNT" -gt "0" ]; then
        echo "✅ Audio device is detected as microphone!"
        echo ""
        echo "🎤 SUCCESS: Device is ready for audio capture!"
    else
        echo "⏳ USB device found but not yet recognized as audio device"
        echo "   This may take 10-30 seconds after USB streaming starts"
        echo "   Try checking again in a few moments"
    fi
else
    echo "❌ USB Device not found - check connections"
fi

echo ""
echo "========================================="
