#include "Diagnostics.h"

#if JUCE_WINDOWS && defined (_M_X64)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 // 2.4.6: the window thread's stack in the hang log (SuspendThread + GetThreadContext) is OFF in normal builds:
 // Chrome's Safe Browsing called the build that had it "dangerous", as it did with the self-closing watchdog.
 // It found the ASIO unplug freeze; build with -DRIFFFORGE_UI_STACK=1 for a one-off diagnostic build.
 #ifndef RIFFFORGE_UI_STACK
  #define RIFFFORGE_UI_STACK 0
 #endif
#endif

namespace Diagnostics
{
namespace
{
    std::atomic<bool> on { false };
    juce::File testFolder;
    juce::CriticalSection lock;
    constexpr juce::int64 kMaxBytes = 5 * 1024 * 1024;

    juce::String yesNo (bool b) { return b ? "yes" : "no"; }

    juce::String bitsToList (const juce::BigInteger& bits, const juce::StringArray& names)
    {
        juce::StringArray out;
        for (int i = 0; i < names.size(); ++i)
            if (bits[i]) out.add (juce::String (i + 1) + " (" + names[i] + ")");
        return out.isEmpty() ? juce::String ("none") : out.joinIntoString (", ");
    }

    juce::String appVersion()
    {
        auto* app = juce::JUCEApplicationBase::getInstance();
        return app != nullptr ? app->getApplicationVersion() : juce::String (ProjectInfo::versionString);
    }
}

juce::File logFile()
{
    auto folder = testFolder;
    if (folder == juce::File())
    {
        folder = juce::File::getSpecialLocation (juce::File::userDesktopDirectory);
        if (! folder.isDirectory()) folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        if (! folder.isDirectory()) folder = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    }
    return folder.getChildFile ("RiffForge diagnostic log.txt");
}

void setFolderForTesting (const juce::File& f) { testFolder = f; }

bool isOn() { return on; }

void log (const juce::String& text)
{
    if (! on) return;
    const juce::ScopedLock sl (lock);
    auto f = logFile();
    const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S");
    juce::String block;
    const auto lines = juce::StringArray::fromLines (text.trimEnd());
    for (int i = 0; i < lines.size(); ++i)
        block << (i == 0 ? "[" + stamp + "] " : juce::String::repeatedString (" ", 22)) << lines[i] << juce::newLine;
    f.appendText (block, false, false, "\n");
}

namespace
{
    std::atomic<juce::uint32> lastBeat { 0 };
    std::atomic<const char*> doing { "starting up" };

   #if RIFFFORGE_UI_STACK
    // 2.4.6: when the window stops answering, where the window's thread is stuck: the program or driver file and
    // the offset in it, for each call (Windows, 64-bit). The thread is paused only while its addresses are read.
    HANDLE uiThread = nullptr;
    juce::String uiStack()
    {
        if (uiThread == nullptr) return {};
        DWORD64 pcs[40] = {};
        int count = 0;
        if (SuspendThread (uiThread) == (DWORD) -1) return {};
        CONTEXT ctx {};
        ctx.ContextFlags = CONTEXT_FULL;
        if (GetThreadContext (uiThread, &ctx))
        {
            for (; count < 40 && ctx.Rip != 0; ++count)
            {
                pcs[count] = ctx.Rip;
                DWORD64 base = 0;
                auto* fn = RtlLookupFunctionEntry (ctx.Rip, &base, nullptr);
                if (fn == nullptr)
                {   // (a leaf function, only where the thread stopped; anything else: the walk ends)
                    if (count > 0) { ++count; break; }
                    ctx.Rip = *(DWORD64*) ctx.Rsp; ctx.Rsp += 8; continue;
                }
                void* handler = nullptr; DWORD64 frame = 0;
                RtlVirtualUnwind (UNW_FLAG_NHANDLER, base, ctx.Rip, fn, &ctx, &handler, &frame, nullptr);
            }
        }
        ResumeThread (uiThread);
        juce::String out;
        for (int i = 0; i < count; ++i)
        {
            HMODULE m = nullptr;
            wchar_t name[MAX_PATH] = {};
            if (GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR> ((uintptr_t) pcs[i]), &m) && m != nullptr)
            {
                GetModuleFileNameW (m, name, MAX_PATH);
                out << "\n  " << juce::File (juce::String (name)).getFileName() << " +0x" << juce::String::toHexString ((juce::int64) (pcs[i] - (DWORD64) m));
            }
            else out << "\n  0x" << juce::String::toHexString ((juce::int64) pcs[i]);
        }
        return out.isEmpty() ? juce::String() : "\nWhere the window's thread is:" + out;
    }
   #else
    juce::String uiStack() { return {}; }
   #endif

    struct Watchdog : juce::Thread
    {
        Watchdog() : juce::Thread ("RiffForge watchdog") {}
        void run() override
        {
            juce::uint32 stuckAt = 0, lastNote = 0;
            while (! threadShouldExit())
            {
                wait (500);
                const auto beat = lastBeat.load();
                if (! on || beat == 0) { stuckAt = 0; continue; }
                const auto now = juce::Time::getMillisecondCounter();
                const auto gap = now - beat;
                if (stuckAt == 0 && gap > 3000)
                {
                    stuckAt = beat; lastNote = now;
                    log ("The window hasn't answered for " + juce::String (gap / 1000.0, 1) + " s. It was busy " + juce::String (doing.load()) + "." + uiStack());
                }
                else if (stuckAt != 0 && gap < 1000)
                {
                    log ("The window answers again, after " + juce::String ((beat - stuckAt) / 1000.0, 1) + " s.");
                    stuckAt = 0;
                }
                else if (stuckAt != 0 && now - lastNote > 30000)
                {
                    lastNote = now;
                    log ("The window still isn't answering (" + juce::String ((int) (gap / 1000)) + " s). It was busy " + juce::String (doing.load()) + ".");
                }
            }
        }
    };
    std::unique_ptr<Watchdog> watchdog;
}

void uiBeat() { lastBeat = juce::jmax ((juce::uint32) 1, juce::Time::getMillisecondCounter()); }
void uiDoing (const char* what) { doing = what; }
void startWatchdog()
{
   #if RIFFFORGE_UI_STACK
    if (uiThread == nullptr)   // (called on the window's thread)
        DuplicateHandle (GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &uiThread,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
   #endif
    if (watchdog == nullptr) { watchdog = std::make_unique<Watchdog>(); watchdog->startThread (juce::Thread::Priority::low); }
}
void stopWatchdog() { if (watchdog != nullptr) { watchdog->stopThread (2000); watchdog.reset(); } }

void setOn (bool newOn, juce::PropertiesFile* settings)
{
    if (settings != nullptr) settings->setValue ("diagnosticLog", newOn);
    if (newOn == on) return;
    if (! newOn) { log ("Diagnostic logging switched off"); on = false; return; }
    on = true;
    auto f = logFile();
    if (f.getSize() > kMaxBytes)
    {   // keep one older file rather than growing forever
        auto old = f.getSiblingFile ("RiffForge diagnostic log (old).txt");
        old.deleteFile();
        f.moveFileTo (old);
    }
    log ("==================== RiffForge " + appVersion() + " - diagnostic logging on ====================\n" + systemReport());
}

void restore (juce::PropertiesFile* settings)
{
    if (settings != nullptr && settings->getBoolValue ("diagnosticLog", false))
        setOn (true, nullptr);
}

juce::String whatItCollects()
{
    return "RiffForge will keep a diagnostic log in a text file on your Desktop:\n"
           "    " + logFile().getFileName() + "\n\n"
           "It records:\n"
           "  - RiffForge's version, your operating system and its version, and your computer's model, processor, memory and screens\n"
           "  - The audio drivers and every audio device your computer lists, by the names your system gives them "
           "(these can include your name, like \"Alex's AirPods\")\n"
           "  - The audio device RiffForge is using: sample rate, buffer size, channels and latency, each time it opens or changes\n"
           "  - Where the delay comes from: the driver, the buffer, the amp rack and each plugin (by name), the extra offset, "
           "and how late you hear yourself, when the device changes, when recording starts and when you set the offset\n"
           "  - What the audio device settings on this page show, and RiffForge's theme, panel and glow settings and window size\n"
           "  - When recording starts and stops, with the TAKES, LEAD IN and input settings, and any error\n"
           "  - If the window stops answering for a few seconds, or clicks reach it seconds late: what it was doing, and when it's back to normal\n\n"
           "It does not record any audio, your songs or their names, or anything you type. "
           "Nothing is sent anywhere: the file stays on your computer until you choose to share it, for example on the RiffForge Discord.\n\n"
           "Logging stays on, even after you restart RiffForge, until you switch it off here.";
}

juce::String systemReport()
{
    using S = juce::SystemStats;
    juce::String r;
    r << "RiffForge " << appVersion() << " (JUCE " << S::getJUCEVersion() << ")\n";
    r << "Operating system: " << S::getOperatingSystemName() << (S::isOperatingSystem64Bit() ? ", 64-bit" : ", 32-bit") << "\n";
    r << "Computer: " << S::getDeviceManufacturer() << " " << S::getDeviceDescription() << "\n";
    r << "Processor: " << S::getCpuModel() << " (" << S::getCpuVendor() << "), " << S::getNumPhysicalCpus() << " cores / "
      << S::getNumCpus() << " threads, " << S::getCpuSpeedInMegahertz() << " MHz\n";
    r << "Memory: " << S::getMemorySizeInMegabytes() << " MB\n";
    r << "Language: " << S::getUserLanguage() << "-" << S::getUserRegion() << "\n";
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr)
    {
        int i = 0;
        for (auto& d : juce::Desktop::getInstance().getDisplays().displays)
            r << "Screen " << ++i << ": " << d.totalArea.getWidth() << " x " << d.totalArea.getHeight() << " points, scale " << d.scale
              << (d.isMain ? " (main)" : "") << "\n";
    }
    return r;
}

juce::String audioReport (juce::AudioDeviceManager& dm)
{
    juce::String r;
    r << "Audio drivers and devices:\n";
    for (auto* type : dm.getAvailableDeviceTypes())
    {
        const bool current = type->getTypeName() == dm.getCurrentAudioDeviceType();
        r << "  " << type->getTypeName() << (current ? "  <- in use" : "") << "\n";
        const auto outs = type->getDeviceNames (false), ins = type->getDeviceNames (true);
        r << "    outputs: " << (outs.isEmpty() ? juce::String ("none") : "\"" + outs.joinIntoString ("\", \"") + "\"") << "\n";
        if (type->hasSeparateInputsAndOutputs())
            r << "    inputs:  " << (ins.isEmpty() ? juce::String ("none") : "\"" + ins.joinIntoString ("\", \"") + "\"") << "\n";
    }
    const auto setup = dm.getAudioDeviceSetup();
    r << "Settings asked for: output \"" << setup.outputDeviceName << "\", input \"" << setup.inputDeviceName << "\", "
      << setup.sampleRate << " Hz, buffer " << setup.bufferSize << ", default inputs " << yesNo (setup.useDefaultInputChannels)
      << ", inputs " << setup.inputChannels.toString (2) << ", outputs " << setup.outputChannels.toString (2) << "\n";
    if (auto* dev = dm.getCurrentAudioDevice())
    {
        r << "Device in use: \"" << dev->getName() << "\" (" << dev->getTypeName() << "), open " << yesNo (dev->isOpen())
          << ", running " << yesNo (dev->isPlaying()) << "\n";
        r << "  " << dev->getCurrentSampleRate() << " Hz, " << dev->getCurrentBufferSizeSamples() << " samples, "
          << dev->getCurrentBitDepth() << "-bit, latency in " << dev->getInputLatencyInSamples() << " / out "
          << dev->getOutputLatencyInSamples() << " samples, xruns " << dev->getXRunCount() << "\n";
        r << "  inputs on:  " << bitsToList (dev->getActiveInputChannels(), dev->getInputChannelNames())
          << "  (of " << dev->getInputChannelNames().size() << ")\n";
        r << "  outputs on: " << bitsToList (dev->getActiveOutputChannels(), dev->getOutputChannelNames())
          << "  (of " << dev->getOutputChannelNames().size() << ")\n";
        juce::StringArray rates; for (auto sr : dev->getAvailableSampleRates()) rates.add (juce::String ((int) sr));
        juce::StringArray sizes; for (auto b : dev->getAvailableBufferSizes()) sizes.add (juce::String (b));
        r << "  rates " << rates.joinIntoString (", ") << "; buffer sizes " << sizes.joinIntoString (", ") << "\n";
    }
    else
        r << "Device in use: none\n";
    r << "CPU load: " << juce::String (dm.getCpuUsage() * 100.0, 1) << "%\n";
    return r;
}

juce::String settingsPageReport (juce::Component& selector)
{
    juce::String r;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (auto* label = dynamic_cast<juce::Label*> (ch))
                if (auto* cb = dynamic_cast<juce::ComboBox*> (label->getAttachedComponent()))
                {
                    const int sel = cb->getSelectedId();
                    r << "  " << label->getText().trimCharactersAtEnd (":") << " box shows \"" << cb->getText() << "\"";
                    r << ", ticked in its list: " << (sel != 0 ? "\"" + cb->getItemText (cb->indexOfItemId (sel)) + "\"" : juce::String ("nothing"));
                    juce::StringArray items;
                    for (int i = 0; i < cb->getNumItems(); ++i) items.add (cb->getItemText (i));
                    r << "  (list: \"" << items.joinIntoString ("\", \"") << "\")\n";
                }
            walk (*ch);
        }
    };
    walk (selector);
    return r.isEmpty() ? juce::String ("  (no device boxes)\n") : r;
}
}
