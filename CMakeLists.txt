cmake_minimum_required(VERSION 3.18.1)
project(tiffany_loader)

add_library(injector SHARED
        injector.cpp
        jni_bridge.cpp)

find_library(log-lib log)
target_link_libraries(injector ${log-lib})
