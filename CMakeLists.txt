cmake_minimum_required(VERSION 3.16)

project(TradeSphere LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_executable(TradeSphere
    main.cpp

  

    BusinessLogic/Services/MarketService.cpp
    BusinessLogic/Services/OrderService.cpp
    BusinessLogic/Services/RiskService.cpp
    BusinessLogic/Services/TradeService.cpp

    BusinessLogic/Strategies/ArbitrageStrategy.cpp
    BusinessLogic/Strategies/MarketMakerStrategy.cpp
    BusinessLogic/Strategies/MomentumStrategy.cpp
    
    Client/CLI/ConsoleUI.cpp
    Client/Controllers/TradeController.cpp

    Repositories/InMemory/OrderRepository.cpp
    Repositories/InMemory/TradeRepository.cpp
    Repositories/InMemory/TraderRepository.cpp


)

target_include_directories(TradeSphere PRIVATE
    ${PROJECT_SOURCE_DIR}
)

if (WIN32)
    target_compile_definitions(TradeSphere PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
