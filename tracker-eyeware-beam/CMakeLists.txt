# The Eyeware Beam SDK (2.2.0 or newer) can be found at https://beam.eyeware.tech/developers/
# Set SDK_EYEWARE_BEAM to the unpacked SDK folder (the one containing include/ and lib/).
set(SDK_EYEWARE_BEAM "" CACHE PATH "Eyeware Beam SDK path")
if(SDK_EYEWARE_BEAM)
    if(WIN32)
        set(beam_platform "win64")
    elseif(APPLE)
        set(beam_platform "macos")
    else()
        set(beam_platform "linux64")
    endif()

    # Skip rather than fail, so builds with an older SDK (e.g. the 1.x SDK in
    # opentrack-depends) still succeed, just without this tracker.
    if(NOT EXISTS "${SDK_EYEWARE_BEAM}/include/eyeware/beam_eye_tracker.h")
        message(WARNING "Skipping the Eyeware Beam tracker: SDK_EYEWARE_BEAM doesn't point at a "
                        "Beam SDK 2.2 or newer (no include/eyeware/beam_eye_tracker.h in ${SDK_EYEWARE_BEAM})")
        return()
    endif()
    if(WIN32 AND NOT "${CMAKE_SIZEOF_VOID_P}" STREQUAL "8")
        message(WARNING "Skipping the Eyeware Beam tracker: Beam SDK 2.x only ships 64-bit Windows libraries")
        return()
    endif()

    if(MSVC)
        add_compile_options(-EHsc)
    endif()
    otr_module(tracker-eyeware-beam)

    target_include_directories(${self} SYSTEM PRIVATE "${SDK_EYEWARE_BEAM}/include")

    if(WIN32)
        target_link_libraries(${self} PRIVATE "${SDK_EYEWARE_BEAM}/lib/${beam_platform}/beam_eye_tracker_client.lib")
        install(FILES "${SDK_EYEWARE_BEAM}/bin/${beam_platform}/beam_eye_tracker_client.dll"
                DESTINATION "${opentrack-libexec}")
    else()
        set(beam_lib "${SDK_EYEWARE_BEAM}/lib/${beam_platform}/libbeam_eye_tracker_client${CMAKE_SHARED_LIBRARY_SUFFIX}")
        target_link_libraries(${self} PRIVATE "${beam_lib}")
        if(APPLE)
            # make-app-bundle.sh runs macdeployqt with -libpath pointing here; it copies
            # the library into the app's Frameworks folder and fixes up the references.
            install(FILES "${beam_lib}" DESTINATION "${opentrack-bin}/Library")
        else()
            install(FILES "${beam_lib}" DESTINATION "${opentrack-libexec}")
        endif()
    endif()
endif()
