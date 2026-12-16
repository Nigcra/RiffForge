# Steinberg's ASIO SDK 2.3.5 (December 2026) declares the driver interface (IASIO) with its own
# ASIOInt32 type where earlier SDKs used long. JUCE's ASIO code (8.0.9 to at least 8.0.15) still
# passes pointers to long and declares its callbacks with long, which MSVC refuses. On Windows both
# are 32-bit, so the fix is only in the declarations: the variables JUCE hands to the driver, and its
# three callbacks' signatures, use ASIOInt32 / ASIOBool. Nothing changes at runtime.
#
# riffforge_asio_compat(<JUCE source dir> <ASIO SDK dir>) adjusts the copy of JUCE this build uses, and
# only when the SDK has ASIOInt32 and JUCE doesn't use it yet. A JUCE that already handles it is left alone.

function(riffforge_asio_compat juce_dir sdk_dir)
    set(file "${juce_dir}/modules/juce_audio_devices/native/juce_ASIO_windows.cpp")
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "RiffForge: can't find JUCE's ASIO code at ${file}")
    endif()
    file(GLOB_RECURSE sdk_headers "${sdk_dir}/*.h")
    set(sdk_has_int32 FALSE)
    foreach(h IN LISTS sdk_headers)
        file(STRINGS "${h}" hits REGEX "ASIOInt32")
        if(hits)
            set(sdk_has_int32 TRUE)
            break()
        endif()
    endforeach()
    file(READ "${file}" src)
    if(NOT sdk_has_int32 OR src MATCHES "ASIOInt32")
        return()
    endif()

    set(before "${src}")
    # the variables JUCE passes to getChannels, getBufferSize, getClockSources and getLatencies
    foreach(decl
            "long totalNumInputChans = 0, totalNumOutputChans = 0;"
            "long inputLatency = 0, outputLatency = 0;"
            "long minBufferSize = 0, maxBufferSize = 0, preferredBufferSize = 0, bufferGranularity = 0;"
            "long totalInChannels = 0, totalOutChannels = 0;"
            "long newPreferredSize = 0;"
            "long numSources = numElementsInArray (clocks);"
            "long newInps = 0, newOuts = 0;")
        string(FIND "${src}" "${decl}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "RiffForge: JUCE's ASIO code has changed (no \"${decl}\"). Check cmake/AsioCompat.cmake against this JUCE version.")
        endif()
        string(REPLACE "long " "ASIOInt32 " fixed "${decl}")
        string(REPLACE "${decl}" "${fixed}" src "${src}")
    endforeach()
    # the callbacks the driver calls (ASIOCallbacks): same change, in their signatures
    foreach(pair
            "static ASIOTime* JUCE_ASIOCALLBACK bufferSwitchTimeInfoCallback (ASIOTime*, long index, long)|static ASIOTime* JUCE_ASIOCALLBACK bufferSwitchTimeInfoCallback (ASIOTime*, ASIOInt32 index, ASIOBool)"
            "static void JUCE_ASIOCALLBACK bufferSwitchCallback (long index, long)|static void JUCE_ASIOCALLBACK bufferSwitchCallback (ASIOInt32 index, ASIOBool)"
            "static long JUCE_ASIOCALLBACK asioMessagesCallback (long selector, long value, void*, double*)|static ASIOInt32 JUCE_ASIOCALLBACK asioMessagesCallback (ASIOInt32 selector, ASIOInt32 value, void*, double*)")
        string(REPLACE "|" ";" parts "${pair}")
        list(GET parts 0 old)
        list(GET parts 1 new)
        string(FIND "${src}" "${old}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "RiffForge: JUCE's ASIO code has changed (no \"${old}\"). Check cmake/AsioCompat.cmake against this JUCE version.")
        endif()
        string(REPLACE "${old}" "${new}" src "${src}")
    endforeach()
    if(NOT src STREQUAL before)
        file(WRITE "${file}" "${src}")
        message(STATUS "RiffForge: adjusted JUCE's ASIO code for ASIO SDK 2.3.5 types (long -> ASIOInt32)")
    endif()
endfunction()
