#to get the include files and add them to the lib target
set(INCLUDE_FILES 
    ${CMAKE_SOURCE_DIR}/include/utils/logger.h
    ${CMAKE_SOURCE_DIR}/include/persistence/customer_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/company_data_access.h
    ${CMAKE_SOURCE_DIR}/include/utils/database.h
    ${CMAKE_SOURCE_DIR}/include/persistence/airplane_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/flight_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/booking_data_access.h
)

#to get the source files and add them to the lib target
set(SRC_FILES
    ${CMAKE_CURRENT_LIST_DIR}/utils/logger.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/customer_data_access.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/company_data_access.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/airplane_data_access.cpp
    ${CMAKE_CURRENT_LIST_DIR}/utils/database.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/flight_data_access.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/booking_data_access.cpp
)

#Create an interface library for stduuid
add_library(stduuid INTERFACE) 
target_include_directories(stduuid 
    INTERFACE
        ${CMAKE_SOURCE_DIR}/third-party/stduuid/include
)
target_link_libraries(stduuid 
    INTERFACE 
        uuid
)

#Create a library target for the source files
add_library(fisoa STATIC "")

target_sources(fisoa 
    PRIVATE ${SRC_FILES} 
    PUBLIC ${INCLUDE_FILES}
)

target_include_directories(fisoa
    PUBLIC 
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(fisoa
    PUBLIC
        SQLiteCpp
        sqlite3
        pthread
        dl
        spdlog::spdlog
        stduuid
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
)