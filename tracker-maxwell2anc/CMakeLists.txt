if(WIN32)
    otr_module(tracker-maxwell2anc)
    target_link_libraries(${self} PRIVATE hid setupapi)
endif()
