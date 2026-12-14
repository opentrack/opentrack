if(WIN32)
    otr_module(tracker-maxwell2anc)
    target_link_libraries(${self} PRIVATE hid setupapi)
    if(MSVC)
        # The window's texts (maxwell2_texts.hpp) are written as UTF-8.
        target_compile_options(${self} PRIVATE /utf-8)
    endif()
endif()
