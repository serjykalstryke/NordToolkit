add_executable(nord-toolkit-demo
    demo/main.cpp
)

target_link_libraries(nord-toolkit-demo PRIVATE nord-toolkit)

add_executable(nord-toolkit-gallery
    gallery/main.cpp
)

target_link_libraries(nord-toolkit-gallery PRIVATE nord-toolkit)
