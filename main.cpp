#include "external/httplib.h"
#include <iostream>
#include <iomanip>
#include <vector>
#include <string>
#include <optional>
#include <limits>
#include <cmath>
#include <algorithm>
#include <random>
#include <chrono>
#include <fstream>
#include <sstream>

enum class PendingType
{
    LimitBuy,
    LimitSell,
    StopLoss,
    TakeProfit
};

struct PendingOrder
{
    PendingType type;
    double triggerPrice;
    int quantity;
};

static void ClearScreen()
{
#ifdef _WIN32
    std::system("cls");
#else
    std::system("clear");
#endif
}

static void Pause()
{
    std::cout << "\n[ENTER] щоб продовжити...";
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    std::cin.get();
}

// -----------------------------
// Safer input helpers
// -----------------------------
static bool ReadInt(const std::string &prompt, int &out)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line))
        return false;
    std::stringstream ss(line);
    int v;
    if (!(ss >> v))
        return false;
    out = v;
    return true;
}

static bool ReadLongLong(const std::string &prompt, long long &out)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line))
        return false;
    std::stringstream ss(line);
    long long v;
    if (!(ss >> v))
        return false;
    out = v;
    return true;
}

static bool ReadDouble(const std::string &prompt, double &out)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line))
        return false;
    std::stringstream ss(line);
    double v;
    if (!(ss >> v))
        return false;
    out = v;
    return true;
}

static bool ReadString(const std::string &prompt, std::string &out)
{
    std::cout << prompt;
    std::string line;
    if (!std::getline(std::cin, line))
        return false;
    out = line;
    return true;
}

// -----------------------------
// Math utils
// -----------------------------
static double Clamp(double x, double lo, double hi)
{
    return std::max(lo, std::min(hi, x));
}

static double Round2(double x)
{
    return std::round(x * 100.0) / 100.0;
}

// -----------------------------
// Domain models
// -----------------------------
enum class Side
{
    Buy,
    Sell
};

static const char *SideStr(Side s)
{
    return (s == Side::Buy) ? "BUY" : "SELL";
}

struct Trade
{
    long long id = 0;
    long long ts = 0;
    Side side = Side::Buy;
    int qty = 0;
    double price = 0.0;
    double fee = 0.0;
    double realizedPnL = 0.0; // realized portion from this fill
};

struct Settings
{
    std::string symbol = "ACME";
    double startingBalance = 100000.0;

    // Execution realism (very simple)
    double feeRate = 0.001;    // 0.1% per trade notional
    double slippageAbs = 0.02; // absolute slippage in price units

    // Market simulation
    double drift = 0.0;      // mean drift per step
    double volatility = 0.8; // stdev per step (price units)
    int chartWidth = 80;
    int chartHeight = 16;
    int chartLookback = 120;

    // Risk
    double varZ = 1.65; // ~95% VaR z-score (approx)
};

struct Position
{
    // qty > 0 long, qty < 0 short, qty == 0 flat
    int qty = 0;
    double avgPrice = 0.0; // average entry price of current position sign
};

// Account with equity tracking
struct Account
{
    double cash = 0.0;
    double equity = 0.0;
    double peakEquity = 0.0;
    double maxDrawdown = 0.0; // absolute drawdown

    // Performance aggregates
    double realizedPnL = 0.0;
    double feesPaid = 0.0;

    int wins = 0;
    int losses = 0;

    // For profit factor
    double grossProfit = 0.0;
    double grossLoss = 0.0;

    void Reset(double startingCash)
    {
        cash = startingCash;
        equity = startingCash;
        peakEquity = startingCash;
        maxDrawdown = 0.0;
        realizedPnL = 0.0;
        feesPaid = 0.0;
        wins = 0;
        losses = 0;
        grossProfit = 0.0;
        grossLoss = 0.0;
    }
};

// -----------------------------
// Price feed (simple random walk)
// -----------------------------
struct PricePoint
{
    long long ts = 0;
    double price = 0.0;
};

class PriceFeed
{
public:
    PriceFeed()
    {
        auto seed = static_cast<unsigned long long>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
        rng_.seed(seed);
    }

    void Reset(double startPrice)
    {
        series_.clear();
        nowTs_ = 1;
        series_.push_back({nowTs_, startPrice});
    }

    long long Now() const { return nowTs_; }

    double Last() const
    {
        if (series_.empty())
            return 0.0;
        return series_.back().price;
    }

    const std::vector<PricePoint> &Series() const { return series_; }

    void SetManual(double price)
    {
        nowTs_++;
        series_.push_back({nowTs_, price});
    }

    void StepSim(const Settings &s)
    {
        std::normal_distribution<double> nd(s.drift, s.volatility);
        double shock = nd(rng_);

        double last = Last();
        double next = std::max(0.01, last + shock);
        nowTs_++;
        series_.push_back({nowTs_, next});
    }

private:
    std::mt19937_64 rng_;
    std::vector<PricePoint> series_;
    long long nowTs_ = 0;
};

// -----------------------------
// Indicators
// -----------------------------
static std::optional<double> SMA(const std::vector<PricePoint> &v, int period)
{
    if (period <= 0)
        return std::nullopt;
    if (static_cast<int>(v.size()) < period)
        return std::nullopt;
    double sum = 0.0;
    for (int i = static_cast<int>(v.size()) - period; i < static_cast<int>(v.size()); ++i)
        sum += v[i].price;
    return sum / static_cast<double>(period);
}

static std::optional<double> EMA(const std::vector<PricePoint> &v, int period)
{
    if (period <= 0)
        return std::nullopt;
    if (static_cast<int>(v.size()) < period)
        return std::nullopt;

    // Standard EMA with smoothing k = 2/(period+1)
    double k = 2.0 / (static_cast<double>(period) + 1.0);

    // Start from SMA of first period
    double ema = 0.0;
    {
        double sum = 0.0;
        for (int i = 0; i < period; ++i)
            sum += v[i].price;
        ema = sum / static_cast<double>(period);
    }

    for (int i = period; i < static_cast<int>(v.size()); ++i)
        ema = v[i].price * k + ema * (1.0 - k);

    return ema;
}

static std::optional<double> RSI(const std::vector<PricePoint> &v, int period)
{
    if (period <= 0)
        return std::nullopt;
    if (static_cast<int>(v.size()) <= period)
        return std::nullopt;

    // Classic Wilder RSI
    double gain = 0.0, loss = 0.0;

    // Initial average gain/loss
    for (int i = 1; i <= period; ++i)
    {
        double diff = v[i].price - v[i - 1].price;
        if (diff >= 0)
            gain += diff;
        else
            loss += -diff;
    }
    gain /= period;
    loss /= period;

    for (int i = period + 1; i < static_cast<int>(v.size()); ++i)
    {
        double diff = v[i].price - v[i - 1].price;
        double g = (diff > 0) ? diff : 0.0;
        double l = (diff < 0) ? -diff : 0.0;
        gain = (gain * (period - 1) + g) / period;
        loss = (loss * (period - 1) + l) / period;
    }

    if (loss <= 1e-12)
        return 100.0;
    double rs = gain / loss;
    double rsi = 100.0 - (100.0 / (1.0 + rs));
    return rsi;
}

// -----------------------------
// Risk analytics helpers
// -----------------------------
static std::optional<double> StdDevReturns(const std::vector<PricePoint> &v, int lookback)
{
    if (lookback <= 2)
        return std::nullopt;
    if (static_cast<int>(v.size()) <= lookback)
        return std::nullopt;

    // simple returns: r_i = (p_i - p_{i-1}) / p_{i-1}
    std::vector<double> r;
    r.reserve(lookback - 1);

    int start = static_cast<int>(v.size()) - lookback;
    for (int i = start + 1; i < static_cast<int>(v.size()); ++i)
    {
        double p0 = v[i - 1].price;
        double p1 = v[i].price;
        if (p0 <= 0)
            continue;
        r.push_back((p1 - p0) / p0);
    }
    if (r.size() < 2)
        return std::nullopt;

    double mean = 0.0;
    for (double x : r)
        mean += x;
    mean /= static_cast<double>(r.size());

    double var = 0.0;
    for (double x : r)
    {
        double d = x - mean;
        var += d * d;
    }
    var /= static_cast<double>(r.size() - 1);

    return std::sqrt(var);
}

// -----------------------------
// Engine state
// -----------------------------
struct Engine
{
    Settings cfg;
    Account acc;
    Position pos;
    PriceFeed feed;
    std::vector<Trade> trades;
    std::vector<PendingOrder> pendingOrders;

    long long nextTradeId = 1;

    void ResetAll(double startPrice = 100.0)
    {
        acc.Reset(cfg.startingBalance);
        pos = Position{};
        trades.clear();
        nextTradeId = 1;
        feed.Reset(startPrice);
        UpdateEquity();
    }

    double MarkPrice() const
    {
        return feed.Last();
    }

    double UnrealizedPnL() const
    {
        if (pos.qty == 0)
            return 0.0;
        return static_cast<double>(pos.qty) * (MarkPrice() - pos.avgPrice);
    }

    void UpdateEquity()
    {
        acc.equity = acc.cash + UnrealizedPnL();
        if (acc.equity > acc.peakEquity)
            acc.peakEquity = acc.equity;
        double dd = acc.peakEquity - acc.equity;
        if (dd > acc.maxDrawdown)
            acc.maxDrawdown = dd;
    }

    double ExecPrice(Side side) const
    {
        double p = MarkPrice();
        if (side == Side::Buy)
            return p + cfg.slippageAbs;
        return std::max(0.01, p - cfg.slippageAbs);
    }

    double FeeForNotional(double notional) const
    {
        return std::abs(notional) * cfg.feeRate;
    }

    bool ExecuteMarket(Side side, int qty)
    {
        if (qty <= 0)
            return false;

        double price = ExecPrice(side);
        double notional = price * static_cast<double>(qty);
        double fee = FeeForNotional(notional);

        double realized = 0.0;

        if (pos.qty == 0)
        {
            pos.qty = (side == Side::Buy) ? qty : -qty;
            pos.avgPrice = price;

            acc.cash += (side == Side::Buy ? -notional : notional);
            acc.cash -= fee;
            acc.feesPaid += fee;

            trades.push_back({nextTradeId++, feed.Now(), side, qty, price, fee, 0.0});
            UpdateEquity();
            return true;
        }

        if ((pos.qty > 0 && side == Side::Buy) || (pos.qty < 0 && side == Side::Sell))
        {
            int oldAbs = std::abs(pos.qty);
            int newAbs = oldAbs + qty;

            pos.avgPrice =
                (pos.avgPrice * oldAbs + price * qty) / static_cast<double>(newAbs);

            pos.qty = (pos.qty > 0) ? newAbs : -newAbs;

            acc.cash += (side == Side::Buy ? -notional : notional);
            acc.cash -= fee;
            acc.feesPaid += fee;

            trades.push_back({nextTradeId++, feed.Now(), side, qty, price, fee, 0.0});
            UpdateEquity();
            return true;
        }

        int posAbs = std::abs(pos.qty);
        int closeQty = std::min(posAbs, qty);
        int openQty = qty - closeQty;

        if (pos.qty > 0 && side == Side::Sell)
            realized += closeQty * (price - pos.avgPrice);
        else if (pos.qty < 0 && side == Side::Buy)
            realized += closeQty * (pos.avgPrice - price);

        if (closeQty == posAbs)
        {
            pos.qty = 0;
            pos.avgPrice = 0.0;
        }
        else
        {
            pos.qty = (pos.qty > 0 ? 1 : -1) * (posAbs - closeQty);
        }

        if (openQty > 0)
        {
            pos.qty = (side == Side::Buy) ? openQty : -openQty;
            pos.avgPrice = price;
        }

        acc.cash += (side == Side::Buy ? -notional : notional);
        acc.cash -= fee;
        acc.feesPaid += fee;

        acc.realizedPnL += realized;

        if (realized > 0)
        {
            acc.wins++;
            acc.grossProfit += realized;
        }
        else if (realized < 0)
        {
            acc.losses++;
            acc.grossLoss += -realized;
        }

        trades.push_back({nextTradeId++, feed.Now(), side, qty, price, fee, realized});
        UpdateEquity();
        return true;
    }

    bool ClosePosition()
    {
        if (pos.qty == 0)
            return false;

        Side side = (pos.qty > 0) ? Side::Sell : Side::Buy;
        int qty = std::abs(pos.qty);
        return ExecuteMarket(side, qty);
    }

    // ✅ ОЦЕ МІСЦЕ — ПРАВИЛЬНЕ
    void StepSimulation(int steps)
    {
        for (int i = 0; i < steps; ++i)
        {
            double p = feed.Last();
            double delta = ((std::rand() % 2001) - 1000) / 10000.0;
            feed.Reset(std::max(0.01, p + delta));
            UpdateEquity();
        }
    }
};


// -----------------------------
// Formatting / views
// -----------------------------
static std::string Money(double x)
{
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << x;
    return os.str();
}

static void PrintTopBar(const Engine &e)
{
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "============================================================\n";
    std::cout << " TradeSphere — DEMO TERMINAL | Symbol: " << e.cfg.symbol << "\n";
    std::cout << "------------------------------------------------------------\n";
    std::cout << " Cash: $" << e.acc.cash
              << " | Equity: $" << e.acc.equity
              << " | Realized: $" << e.acc.realizedPnL
              << " | Fees: $" << e.acc.feesPaid << "\n";
    std::cout << " Price: $" << e.MarkPrice()
              << " | PosQty: " << e.pos.qty
              << " | Avg: " << e.pos.avgPrice
              << " | U-PnL: $" << e.UnrealizedPnL() << "\n";
    std::cout << "============================================================\n";
}

static void ShowAccountOverview(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    std::cout << "\n[ACCOUNT OVERVIEW]\n";
    std::cout << "Starting balance : $" << e.cfg.startingBalance << "\n";
    std::cout << "Cash            : $" << e.acc.cash << "\n";
    std::cout << "Equity          : $" << e.acc.equity << "\n";
    std::cout << "Peak equity     : $" << e.acc.peakEquity << "\n";
    std::cout << "Max drawdown    : $" << e.acc.maxDrawdown << "\n";
    std::cout << "Realized PnL     : $" << e.acc.realizedPnL << "\n";
    std::cout << "Unrealized PnL   : $" << e.UnrealizedPnL() << "\n";
    std::cout << "Fees paid        : $" << e.acc.feesPaid << "\n";
    std::cout << "Win/Loss trades  : " << e.acc.wins << "/" << e.acc.losses << "\n";

    double profitFactor = (e.acc.grossLoss > 1e-12) ? (e.acc.grossProfit / e.acc.grossLoss) : 0.0;
    std::cout << "Profit factor    : " << profitFactor << "\n";

    Pause();
}

static void ShowOpenPosition(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    std::cout << "\n[OPEN POSITION]\n";
    if (e.pos.qty == 0)
    {
        std::cout << "No open position.\n";
        Pause();
        return;
    }

    std::cout << "Side     : " << ((e.pos.qty > 0) ? "LONG" : "SHORT") << "\n";
    std::cout << "Quantity : " << std::abs(e.pos.qty) << "\n";
    std::cout << "AvgPrice : " << e.pos.avgPrice << "\n";
    std::cout << "Mark     : " << e.MarkPrice() << "\n";
    std::cout << "Unrealized PnL: $" << e.UnrealizedPnL() << "\n";

    Pause();
}

static void ShowTradeHistory(const Engine &e, int lastN = 30)
{
    ClearScreen();
    PrintTopBar(e);

    std::cout << "\n[TRADE HISTORY] (last " << lastN << ")\n";
    std::cout << "ID   TS   SIDE  QTY   PRICE     FEE      REALIZED\n";
    std::cout << "--------------------------------------------------\n";

    int n = static_cast<int>(e.trades.size());
    int start = std::max(0, n - lastN);
    for (int i = start; i < n; ++i)
    {
        const Trade &t = e.trades[i];
        std::cout << std::setw(4) << t.id << " "
                  << std::setw(4) << t.ts << " "
                  << std::setw(4) << SideStr(t.side) << " "
                  << std::setw(4) << t.qty << " "
                  << std::setw(8) << std::fixed << std::setprecision(2) << t.price << " "
                  << std::setw(8) << t.fee << " "
                  << std::setw(10) << t.realizedPnL << "\n";
    }

    Pause();
}

static void ShowPnLAnalysis(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    std::cout << "\n[PNL ANALYSIS]\n";
    std::cout << "Realized PnL   : $" << e.acc.realizedPnL << "\n";
    std::cout << "Unrealized PnL : $" << e.UnrealizedPnL() << "\n";
    std::cout << "Total PnL      : $" << (e.acc.realizedPnL + e.UnrealizedPnL()) << "\n";
    std::cout << "Fees paid      : $" << e.acc.feesPaid << "\n";

    double net = (e.acc.realizedPnL + e.UnrealizedPnL()) - e.acc.feesPaid;
    std::cout << "Net after fees : $" << net << "\n";

    int total = e.acc.wins + e.acc.losses;
    double winrate = (total > 0) ? (100.0 * e.acc.wins / total) : 0.0;
    std::cout << "Trades (W/L)   : " << e.acc.wins << "/" << e.acc.losses << "\n";
    std::cout << "Winrate        : " << winrate << "%\n";

    double pf = (e.acc.grossLoss > 1e-12) ? (e.acc.grossProfit / e.acc.grossLoss) : 0.0;
    std::cout << "Profit factor  : " << pf << "\n";

    Pause();
}

// -----------------------------
// ASCII chart
// -----------------------------
static void ShowPriceChartASCII(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    const auto &s = e.feed.Series();
    int lookback = std::min(e.cfg.chartLookback, static_cast<int>(s.size()));
    if (lookback < 5)
    {
        std::cout << "\nNot enough data for chart.\n";
        Pause();
        return;
    }

    std::vector<double> prices;
    prices.reserve(lookback);
    for (int i = static_cast<int>(s.size()) - lookback; i < static_cast<int>(s.size()); ++i)
        prices.push_back(s[i].price);

    double mn = *std::min_element(prices.begin(), prices.end());
    double mx = *std::max_element(prices.begin(), prices.end());
    if (mx - mn < 1e-9)
        mx = mn + 1.0;

    int W = e.cfg.chartWidth;
    int H = e.cfg.chartHeight;

    // resample prices to width W
    std::vector<double> res;
    res.reserve(W);
    for (int x = 0; x < W; ++x)
    {
        double t = (W == 1) ? 0.0 : (static_cast<double>(x) / (W - 1));
        int idx = static_cast<int>(t * (prices.size() - 1));
        idx = std::max(0, std::min(idx, static_cast<int>(prices.size() - 1)));
        res.push_back(prices[idx]);
    }

    std::vector<std::string> grid(H, std::string(W, ' '));

    auto yOf = [&](double p)
    {
        double norm = (p - mn) / (mx - mn); // 0..1
        int y = static_cast<int>(std::round((1.0 - norm) * (H - 1)));
        return std::max(0, std::min(y, H - 1));
    };

    // plot
    for (int x = 0; x < W; ++x)
    {
        int y = yOf(res[x]);
        grid[y][x] = '*';
    }

    // axis labels
    std::cout << "\n[PRICE CHART] last " << lookback << " points | min=" << mn << " max=" << mx << "\n\n";
    for (int y = 0; y < H; ++y)
    {
        // left price label at some rows
        if (y == 0)
            std::cout << std::setw(8) << mx << " |";
        else if (y == H - 1)
            std::cout << std::setw(8) << mn << " |";
        else
            std::cout << std::setw(8) << " " << " |";

        std::cout << grid[y] << "\n";
    }

    std::cout << std::setw(8) << " " << " +";
    for (int i = 0; i < W; ++i)
        std::cout << "-";
    std::cout << "\n";

    Pause();
}

// -----------------------------
// Indicators view
// -----------------------------
static void ShowIndicators(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    const auto &s = e.feed.Series();

    int pSMA = 20, pEMA = 20, pRSI = 14;

    auto sma = SMA(s, pSMA);
    auto ema = EMA(s, pEMA);
    auto rsi = RSI(s, pRSI);

    std::cout << "\n[INDICATORS]\n";
    std::cout << "SMA(" << pSMA << "): " << (sma ? Money(*sma) : "N/A") << "\n";
    std::cout << "EMA(" << pEMA << "): " << (ema ? Money(*ema) : "N/A") << "\n";
    std::cout << "RSI(" << pRSI << "): " << (rsi ? Money(*rsi) : "N/A") << "\n";

    if (rsi)
    {
        if (*rsi >= 70.0)
            std::cout << "RSI сигнал: OVERBOUGHT (>=70)\n";
        else if (*rsi <= 30.0)
            std::cout << "RSI сигнал: OVERSOLD (<=30)\n";
        else
            std::cout << "RSI сигнал: NEUTRAL\n";
    }

    Pause();
}

// -----------------------------
// Risk analysis view
// -----------------------------
static void ShowRiskAnalysis(const Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    const auto &s = e.feed.Series();

    std::cout << "\n[RISK ANALYSIS]\n";
    std::cout << "Max drawdown ($): " << e.acc.maxDrawdown << "\n";

    // estimate volatility from returns
    auto vol = StdDevReturns(s, 60);
    if (vol)
    {
        std::cout << "StdDev returns (60): " << (*vol * 100.0) << "%\n";

        // very rough 1-step VaR on current equity exposure
        double equity = e.acc.equity;
        double var = e.cfg.varZ * (*vol) * equity;
        std::cout << "VaR(approx, 95%, 1 step): $" << var << "\n";
    }
    else
    {
        std::cout << "Volatility: N/A (not enough data)\n";
        std::cout << "VaR: N/A\n";
    }

    // position exposure
    double exposure = std::abs(static_cast<double>(e.pos.qty) * e.MarkPrice());
    std::cout << "Position exposure: $" << exposure << "\n";

    // simple risk note
    if (exposure > e.acc.equity * 0.50)
        std::cout << "⚠️ Високий ризик: exposure > 50% equity\n";
    else
        std::cout << "Ризик: помірний/низький (за цим правилом)\n";

    Pause();
}
static void ProcessPendingOrders(Engine &e)
{
    for (auto it = e.pendingOrders.begin(); it != e.pendingOrders.end();)
    {
        bool trigger = false;
        double price = e.MarkPrice();

        switch (it->type)
        {
        case PendingType::LimitBuy:
            trigger = price <= it->triggerPrice;
            break;
        case PendingType::LimitSell:
            trigger = price >= it->triggerPrice;
            break;
        case PendingType::StopLoss:
            trigger = price <= it->triggerPrice;
            break;
        case PendingType::TakeProfit:
            trigger = price >= it->triggerPrice;
            break;
        }

        if (trigger)
        {
            if (it->type == PendingType::LimitBuy)
                e.ExecuteMarket(Side::Buy, it->quantity);
            else
                e.ExecuteMarket(Side::Sell, it->quantity);

            it = e.pendingOrders.erase(it);
        }
        else
        {
            ++it;
        }
    }
}
// -----------------------------
// Trading actions UI
// -----------------------------
static void ActionBuy(Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    int qty;
    if (!ReadInt("BUY market qty: ", qty))
        return;
    if (qty <= 0)
        return;

    bool ok = e.ExecuteMarket(Side::Buy, qty);
    std::cout << (ok ? "✅ Executed BUY\n" : "❌ Failed BUY\n");
    Pause();
}

static void ActionSell(Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    int qty;
    if (!ReadInt("SELL market qty: ", qty))
        return;
    if (qty <= 0)
        return;

    bool ok = e.ExecuteMarket(Side::Sell, qty);
    std::cout << (ok ? "✅ Executed SELL\n" : "❌ Failed SELL\n");
    Pause();
}

static void ActionClose(Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    if (e.pos.qty == 0)
    {
        std::cout << "No position to close.\n";
        Pause();
        return;
    }

    bool ok = e.ClosePosition();
    std::cout << (ok ? "✅ Position closed\n" : "❌ Close failed\n");
    Pause();
}

static void ActionManualPrice(Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    double p;
    if (!ReadDouble("Set new market price: ", p))
        return;
    if (p <= 0.0)
        return;

    e.feed.SetManual(p);
    e.UpdateEquity();
    ProcessPendingOrders(e);

    std::cout << "✅ Price updated.\n";
    Pause();
}

static void ActionSimSteps(Engine &e)
{
    ClearScreen();
    PrintTopBar(e);

    int n;
    if (!ReadInt("Simulate steps (e.g. 10 / 100): ", n))
        return;
    n = std::max(1, std::min(n, 50000));

    for (int i = 0; i < n; ++i)
        e.feed.StepSim(e.cfg);
    ProcessPendingOrders(e);

    e.UpdateEquity();

    std::cout << "✅ Simulated " << n << " steps.\n";
    Pause();
}

// -----------------------------
// Settings menu
// -----------------------------
static void ShowSettings(Engine &e)
{
    while (true)
    {
        ClearScreen();
        PrintTopBar(e);

        std::cout << "\n[SETTINGS]\n";
        std::cout << "1) Symbol             : " << e.cfg.symbol << "\n";
        std::cout << "2) Fee rate           : " << e.cfg.feeRate << " (e.g. 0.001 = 0.1%)\n";
        std::cout << "3) Slippage abs       : " << e.cfg.slippageAbs << "\n";
        std::cout << "4) Sim drift          : " << e.cfg.drift << "\n";
        std::cout << "5) Sim volatility     : " << e.cfg.volatility << "\n";
        std::cout << "6) Chart width        : " << e.cfg.chartWidth << "\n";
        std::cout << "7) Chart height       : " << e.cfg.chartHeight << "\n";
        std::cout << "8) Chart lookback     : " << e.cfg.chartLookback << "\n";
        std::cout << "9) VaR z-score        : " << e.cfg.varZ << "\n";
        std::cout << "10) Reset demo account (100000$) and price series\n";
        std::cout << "0) Back\n";

        std::cout << "\nChoice: ";
        std::string line;
        if (!std::getline(std::cin, line))
            return;
        int c = 0;
        try
        {
            c = std::stoi(line);
        }
        catch (...)
        {
            c = -1;
        }

        if (c == 0)
            return;

        if (c == 1)
        {
            std::string s;
            if (ReadString("New symbol: ", s) && !s.empty())
                e.cfg.symbol = s;
        }
        else if (c == 2)
        {
            double x;
            if (ReadDouble("New fee rate: ", x))
                e.cfg.feeRate = Clamp(x, 0.0, 0.05);
        }
        else if (c == 3)
        {
            double x;
            if (ReadDouble("New slippage abs: ", x))
                e.cfg.slippageAbs = Clamp(x, 0.0, 1000.0);
        }
        else if (c == 4)
        {
            double x;
            if (ReadDouble("New drift: ", x))
                e.cfg.drift = Clamp(x, -1000.0, 1000.0);
        }
        else if (c == 5)
        {
            double x;
            if (ReadDouble("New volatility: ", x))
                e.cfg.volatility = Clamp(x, 0.0, 1000.0);
        }
        else if (c == 6)
        {
            int x;
            if (ReadInt("New chart width (30..160): ", x))
                e.cfg.chartWidth = std::max(30, std::min(x, 160));
        }
        else if (c == 7)
        {
            int x;
            if (ReadInt("New chart height (8..30): ", x))
                e.cfg.chartHeight = std::max(8, std::min(x, 30));
        }
        else if (c == 8)
        {
            int x;
            if (ReadInt("New chart lookback (30..1000): ", x))
                e.cfg.chartLookback = std::max(30, std::min(x, 1000));
        }
        else if (c == 9)
        {
            double x;
            if (ReadDouble("New VaR z-score (1.0..3.0): ", x))
                e.cfg.varZ = Clamp(x, 1.0, 3.0);
        }
        else if (c == 10)
        {
            double p;
            if (!ReadDouble("Reset start price (e.g. 100): ", p))
                p = 100.0;
            if (p <= 0.0)
                p = 100.0;
            e.acc.Reset(e.cfg.startingBalance);
            e.pos = Position{};
            e.trades.clear();
            e.nextTradeId = 1;
            e.feed.Reset(p);
            e.UpdateEquity();
        }
    }
}

// -----------------------------
// Main menu
// -----------------------------
static void PrintMenu()
{
    std::cout << "\n";
    std::cout << "1. BUY market\n";
    std::cout << "2. SELL market\n";
    std::cout << "3. CLOSE position\n";
    std::cout << "4. SET market price (manual)\n";
    std::cout << "5. SIMULATE N steps (random walk)\n";
    std::cout << "6. Account overview\n";
    std::cout << "7. Open position details\n";
    std::cout << "8. PnL analysis\n";
    std::cout << "9. Trade history\n";
    std::cout << "10. Price chart (ASCII)\n";
    std::cout << "11. Indicators (SMA/EMA/RSI)\n";
    std::cout << "12. Risk analysis (DD/Vol/VaR)\n";
    std::cout << "13. Settings\n";
    std::cout << "14. Limit BUY\n";
    std::cout << "15. Limit SELL\n";
    std::cout << "16. Stop Loss\n";
    std::cout << "17. Take Profit\n";
    std::cout << "18. Show pending orders\n";
    std::cout << "0. Exit\n";
}

// -----------------------------
// Entry point
// -----------------------------
int main(int argc, char** argv)
{
    Engine e;
    e.cfg = Settings{};
    e.ResetAll(100.0);

    // =============================
    // WEB MODE
    // =============================
   if (argc > 1 && std::string(argv[1]) == "web")
{
    httplib::Server server;

    // ---------- HTML ----------
    server.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("web/index.html");
        if (!f.is_open()) {
            res.set_content("index.html not found", "text/plain");
            return;
        }
        std::stringstream ss;
        ss << f.rdbuf();
        res.set_content(ss.str(), "text/html");
    });

    // ⬇⬇⬇ ОЦЕ СЮДИ ⬇⬇⬇

    // ---------- CSS ----------
    server.Get("/styles.css", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("web/styles.css");
        if (!f.is_open()) {
            res.set_content("styles.css not found", "text/plain");
            return;
        }
        std::stringstream ss;
        ss << f.rdbuf();
        res.set_content(ss.str(), "text/css");
    });

    // ---------- JS ----------
    server.Get("/app.js", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream f("web/app.js");
        if (!f.is_open()) {
            res.set_content("app.js not found", "text/plain");
            return;
        }
        std::stringstream ss;
        ss << f.rdbuf();
        res.set_content(ss.str(), "application/javascript");
    });

    // ⬆⬆⬆ ДО ЦЬОГО МІСЦЯ ⬆⬆⬆

    // ---------- API ----------

    server.Post("/api/price", [&](const httplib::Request& req, httplib::Response&) {
    if (!req.has_param("price")) return;
    double p = std::stod(req.get_param_value("price"));
    e.feed.SetManual(p);   // ми це зараз додамо
    });


    server.Get("/api/state", [&](const httplib::Request&, httplib::Response& res) {
        std::ostringstream j;
        j << "{"
          << "\"price\":" << e.MarkPrice() << ","
          << "\"cash\":" << e.acc.cash << ","
          << "\"equity\":" << e.acc.equity
          << "}";
        res.set_content(j.str(), "application/json");
    });

    server.Get("/api/account", [&](const httplib::Request&, httplib::Response& res) {
        std::ostringstream j;
        j << "{"
          << "\"cash\":" << e.acc.cash << ","
          << "\"equity\":" << e.acc.equity << ","
          << "\"position\":" << e.pos.qty << ","
          << "\"avg_price\":" << e.pos.avgPrice
          << "}";
        res.set_content(j.str(), "application/json");
    });

    server.Get("/api/history", [&](const httplib::Request&, httplib::Response& res) {
        std::ostringstream j;
        j << "[";
        for (size_t i = 0; i < e.trades.size(); ++i) {
            if (i) j << ",";
            const auto& t = e.trades[i];
            j << "{"
              << "\"side\":\"" << (t.side == Side::Buy ? "BUY" : "SELL") << "\","
              << "\"price\":" << t.price << ","
              << "\"qty\":" << t.qty
              << "}";
        }
        j << "]";
        res.set_content(j.str(), "application/json");
    });

    server.Post("/api/buy", [&](const httplib::Request&, httplib::Response&) {
        e.ExecuteMarket(Side::Buy, 1);
    });

    server.Post("/api/sell", [&](const httplib::Request&, httplib::Response&) {
        e.ExecuteMarket(Side::Sell, 1);
    });

    server.Post("/api/sim", [&](const httplib::Request&, httplib::Response&) {
        e.StepSimulation(10);
    });

    std::cout << "🌐 Web UI running at http://localhost:8080\n";
    server.listen("0.0.0.0", 8080);
    return 0;
}
}