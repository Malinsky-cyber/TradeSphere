
#include <iostream>
#include <string>
#include <limits>
#include <stdexcept>

#include "../../Infrastructure/DI/ServiceContainer.h"
#include "../../Infrastructure/Logging/Logger.h"
#include "../../Interfaces/Services/ITradeService.h"
namespace TradeSphere
{
    namespace Client
    {
        namespace CLI
        {

            using TradeSphere::Infrastructure::DI::ServiceContainer;
            using TradeSphere::Infrastructure::Logging::Logger;

            using TradeSphere::Interfaces::Services::IMarketService;
            using TradeSphere::Interfaces::Services::IOrderService;
            using TradeSphere::Interfaces::Services::IRiskService;
            using TradeSphere::Interfaces::Services::ITradeService;

            // --------------------------------------------------------
            // ConsoleUI
            // --------------------------------------------------------
            class ConsoleUI final
            {
            public:
                explicit ConsoleUI(ServiceContainer &container)
                    : container_(container)
                {
                    container_.Validate();
                }

                // ----------------------------------------------------
                // Main loop
                // ----------------------------------------------------
                void Run()
                {
                    Logger::Info("ConsoleUI started");

                    bool running = true;
                    while (running)
                    {
                        PrintMenu_();

                        int choice = ReadInt_("Select option");
                        switch (choice)
                        {
                        case 1:
                            ShowStats_();
                            break;
                        case 2:
                            ListOrders_();
                            break;
                        case 3:
                            ListTrades_();
                            break;
                        case 0:
                            running = false;
                            break;
                        default:
                            std::cout << "Unknown option\n";
                            break;
                        }
                    }

                    Logger::Info("ConsoleUI stopped");
                }

            private:
                // ----------------------------------------------------
                // Menu
                // ----------------------------------------------------
                void PrintMenu_() const
                {
                    std::cout << "\n==============================\n";
                    std::cout << " TradeSphere Console UI\n";
                    std::cout << "==============================\n";
                    std::cout << "1. Show system stats\n";
                    std::cout << "2. List orders\n";
                    std::cout << "3. List trades\n";
                    std::cout << "0. Exit\n";
                    std::cout << "------------------------------\n";
                }

                // ----------------------------------------------------
                // Actions
                // ----------------------------------------------------
                void ShowStats_()
                {
                    auto orderService = container_.OrderService();
                    auto tradeService = container_.TradeService();

                    std::cout << "\n--- System stats ---\n";
                    std::cout << "Orders count: "
                              << orderService->CountOrders() << "\n";

                    std::cout << "Active orders: "
                              << orderService->CountActiveOrders() << "\n";

                    std::cout << "Trades count: "
                              << tradeService->Count() << "\n";

                    std::cout << "Total turnover: "
                              << tradeService->TotalTurnover() << "\n";
                }

                void ListOrders_()
                {
                    auto orderService = container_.OrderService();
                    auto orders = orderService->GetActiveOrders();

                    std::cout << "\n--- Active orders ---\n";

                    if (orders.empty())
                    {
                        std::cout << "(no active orders)\n";
                        return;
                    }

                    for (const auto &o : orders)
                    {
                        std::cout << o << "\n";
                    }
                }

                void ListTrades_()
                {
                    auto tradeService = container_.TradeService();
                    auto trades = tradeService->GetAll();

                    std::cout << "\n--- Trades ---\n";

                    if (trades.empty())
                    {
                        std::cout << "(no trades)\n";
                        return;
                    }

                    for (const auto &t : trades)
                    {
                        std::cout << t << "\n";
                    }
                }

                // ----------------------------------------------------
                // Input helpers
                // ----------------------------------------------------
                static int ReadInt_(const std::string &prompt)
                {
                    int value;
                    while (true)
                    {
                        std::cout << prompt << ": ";
                        if (std::cin >> value)
                            return value;

                        std::cin.clear();
                        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                        std::cout << "Invalid input, try again\n";
                    }
                }

            private:
                ServiceContainer &container_;
            };

            // --------------------------------------------------------
            // Helper to run UI
            // --------------------------------------------------------
            void RunConsoleUI(ServiceContainer &container)
            {
                ConsoleUI ui(container);
                ui.Run();
            }

        } // namespace CLI
    } // namespace Client
} // namespace TradeSphere
