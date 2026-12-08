#to get the include files and add them to the lib target
set(INCLUDE_FILES 
    ${CMAKE_SOURCE_DIR}/include/utils/logger.h
    ${CMAKE_SOURCE_DIR}/include/persistence/customer_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/company_data_access.h
    ${CMAKE_SOURCE_DIR}/include/utils/database.h
    ${CMAKE_SOURCE_DIR}/include/persistence/airplane_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/flight_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/booking_data_access.h
    ${CMAKE_SOURCE_DIR}/include/persistence/db_error.h
    ${CMAKE_SOURCE_DIR}/include/persistence/dao_guard.h
    ${CMAKE_SOURCE_DIR}/include/persistence/db_connection_pool.h
    ${CMAKE_SOURCE_DIR}/include/persistence/schema_migrator.h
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
    ${CMAKE_CURRENT_LIST_DIR}/persistence/db_error.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/db_connection_pool.cpp
    ${CMAKE_CURRENT_LIST_DIR}/persistence/schema_migrator.cpp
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

#Persistence + utils library: plain C++ (no Qt). The business and persistence
#layers must stay Qt-free so that they can be unit-tested without an event loop.
add_library(fisoa_persistence STATIC "")

target_sources(fisoa_persistence
    PRIVATE ${SRC_FILES}
    PUBLIC ${INCLUDE_FILES}
)

target_include_directories(fisoa_persistence
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(fisoa_persistence
    PUBLIC
        SQLiteCpp
        sqlite3
        pthread
        dl
        spdlog::spdlog
        stduuid
)

#Umbrella target used by the application: the Qt-free library + Qt
add_library(fisoa INTERFACE)

target_link_libraries(fisoa
    INTERFACE
        fisoa_persistence
        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
)
