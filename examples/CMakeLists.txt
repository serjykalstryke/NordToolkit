add_executable(nord-toolkit-demo
    demo/main.cpp
)

target_link_libraries(nord-toolkit-demo PRIVATE nord-toolkit)

add_executable(nord-toolkit-gallery
    gallery/main.cpp
)

target_link_libraries(nord-toolkit-gallery PRIVATE nord-toolkit)

if(NORD_ENABLE_SDL3)
    install(TARGETS nord-toolkit-gallery
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
