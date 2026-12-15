#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>

#include "qant/backtestConfig.h"
#include "qant/backtester.h"
#include "qant/profiler.h"
#include "qant/metrics.h"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <vector>
#include <string>
namespace py = pybind11;


//C-style array (row-major) and forces only accepting a numpy array
using Array2D = py::array_t<double, py::array::c_style | py::array::forcecast>;

namespace {
    

    qant::TableView asTableView(const Array2D& arr, const char* name) {

        if(arr.ndim() != 2) {
            throw std::invalid_argument(std::string(name) + " must be a 2D array (nDays, nSymbols)");
        }
        
        const auto nDays = static_cast<qant::Index>(arr.shape(0));
        const auto nSymbols = static_cast<qant::Index>(arr.shape(1));
        const auto count = static_cast<std::size_t>(arr.size());
        
        return qant::TableView(std::span<const double>(arr.data(), count), nDays, nSymbols);

    }

    template<typename T>
    py::array_t<T> vecTo1D(const std::vector<T>& vec) {
    
        return py::array_t<T>(static_cast<py::ssize_t>(vec.size()), vec.data());
    
    }

    py::array_t<double> positionsTo2D(const std::vector<double>& flat, qant::Index nSymbols) {
        
        if(nSymbols == 0) {
            return py::array_t<double>({py::ssize_t{0}, py::ssize_t{0}}, nullptr);
        }
        if(flat.size() % static_cast<std::size_t>(nSymbols) != 0) {
            throw std::runtime_error("Positions length is not divisible by the number of symbols.");
        }
        const auto nDays = static_cast<py::ssize_t>(flat.size() / static_cast<std::size_t>(nSymbols));
        
        return py::array_t<double>({nDays, static_cast<py::ssize_t>(nSymbols)}, flat.data());

    }

    


}


PYBIND11_MODULE(_engine, m) {
    m.doc() = "Qant C++ backtesting engine";
    //m.def("add", [](int a, int b) { return a + b; });
    m.attr("__author__") = "Dhruv Sharma";
    m.attr("__version__") = "0.1.0";
    py::class_<qant::BacktestConfig>(m, "BacktestConfig")
    .def(py::init([](double initial_cash,
                         double cash_buffer,
                         double slippage,
                         double commission,
                         bool whole_share_sizing) {
                 qant::BacktestConfig cfg;
                 cfg.initialCash = initial_cash;
                 cfg.cashBuffer = cash_buffer;
                 cfg.slippage = slippage;
                 cfg.commission = commission;
                 cfg.wholeShareSizing = whole_share_sizing;
                 return cfg;
             }),
             py::arg("initial_cash") = 10000.0,
             py::arg("cash_buffer") = 0.02,
             py::arg("slippage") = 0.0,
             py::arg("commission") = 0.0,
             py::arg("whole_share_sizing") = false)
    .def("validate", &qant::BacktestConfig::validate)
    .def_readwrite("initial_cash", &qant::BacktestConfig::initialCash)
    .def_readwrite("cash_buffer", &qant::BacktestConfig::cashBuffer)
    .def_readwrite("slippage", &qant::BacktestConfig::slippage)
    .def_readwrite("commission", &qant::BacktestConfig::commission)
    .def_readwrite("whole_share_sizing", &qant::BacktestConfig::wholeShareSizing);

    py::class_<qant::BacktestResult>(m, "BacktestResult")
    .def_property_readonly("equity", [](const qant::BacktestResult& r) { return vecTo1D(r.equity); })
    .def_property_readonly("cash", [](const qant::BacktestResult& r) { return vecTo1D(r.cash); })
    .def_property_readonly("skipped_buy_days", [](const qant::BacktestResult& r) { return vecTo1D(r.skippedBuyDays); })
    .def_readonly("trades", &qant::BacktestResult::trades)
    .def("positions_2d", [](const qant::BacktestResult& r, qant::Index nSymbols) {
        return positionsTo2D(r.positions, nSymbols);
    }, py::arg("n_symbols"));

    py::class_<qant::Backtester>(m, "Backtester")
    .def(py::init<const qant::BacktestConfig&, qant::Index>(),
         py::arg("config"), py::arg("n_symbols"))
    .def("run", [](qant::Backtester& self,
               const Array2D& opens,
               const Array2D& closes,
               const Array2D& weights) {
        const auto opensView   = asTableView(opens, "opens");
        const auto closesView  = asTableView(closes, "closes");
        const auto weightsView = asTableView(weights, "weights");

        qant::BacktestResult result;
        {
            py::gil_scoped_release release;
            self.run(opensView, closesView, weightsView, result);
        }

        py::dict out;
        py::dict trades;
        out["equity"] = vecTo1D(result.equity);
        out["cash"]   = vecTo1D(result.cash);
        out["positions"] = positionsTo2D(result.positions, weightsView.nSymbols());
        out["skipped_buy_days"] = vecTo1D(result.skippedBuyDays);
        
        /*
        We use int64_t for Days and Symbols instead of Index because
        Index is really just a size_t which is unsigned. Pandas uses int64_t.
        If we kept size_t, subtraction that reached into the negatives, would roll back to a massive number.
        */

        py::array_t<std::int64_t> days(result.trades.size());
        auto viewDays = days.mutable_unchecked<1>();
        
        py::array_t<std::int64_t> symbols(result.trades.size());
        auto viewSymbols = symbols.mutable_unchecked<1>();
        
        py::array_t<double> shares(result.trades.size());
        auto viewShares = shares.mutable_unchecked<1>();
        
        py::array_t<double> prices(result.trades.size());
        auto viewPrices = prices.mutable_unchecked<1>();
        
        py::array_t<double> commissions(result.trades.size());
        auto viewCommissions = commissions.mutable_unchecked<1>();
        
        
        for (qant::Index i = 0; i < result.trades.size(); i++) {
            const auto t = result.trades[i];
            viewDays(i) = static_cast<std::int64_t>(t.day_);
            viewSymbols(i) = static_cast<std::int64_t>(t.symbol_);
            viewShares(i) = t.shares_;
            viewPrices(i) = t.price_;
            viewCommissions(i) = t.commission_;
        }

        trades["date"] = days;
        trades["symbol"] = symbols;
        trades["shares"] = shares;
        trades["prices"] = prices;
        trades["commissions"] = commissions;

        out["trades"] = trades;

        return out;
    }, py::arg("opens"), py::arg("closes"), py::arg("weights"));
    
    py::class_<qant::ProfileResult>(m, "ProfileResult")
    .def_readonly("min_ms", &qant::ProfileResult::minMs)
    .def_readonly("max_ms", &qant::ProfileResult::maxMs)
    .def_readonly("median_ms", &qant::ProfileResult::medianMs)
    .def_readonly("avg_ms", &qant::ProfileResult::avgMs)
    .def_readonly("times_ms", &qant::ProfileResult::timesMs);

    m.def(
        "profile_backtest",
        [](const qant::BacktestConfig& config,
        qant::Index nSymbols,
        const Array2D& opens,
        const Array2D& closes,
        const Array2D& weights,
        int runs) {
            const auto opens_view = asTableView(opens, "opens");
            const auto closes_view = asTableView(closes, "closes");
            const auto weights_view = asTableView(weights, "weights");

            py::gil_scoped_release release;
            return qant::profileBacktest(config, nSymbols, opens_view, closes_view, weights_view, runs);
        },
        py::arg("config"),
        py::arg("n_symbols"),
        py::arg("opens"),
        py::arg("closes"),
        py::arg("weights"),
        py::arg("runs") = 10
    );

    m.def(
        "compute_metrics",
        [](const Array2D& equity,
        double years,
        double risk_free_rate,
        int periods_per_year){
            if(equity.ndim() != 1) {
                throw std::invalid_argument("Equity must be a one dimensional array.");
            }

            std::span<const double> view(equity.data(), static_cast<std::size_t>(equity.size()));

            qant::Metrics m = qant::computeMetrics(view, years, risk_free_rate, periods_per_year);

            py::dict out;
            out["total_return"] = m.totalReturn;
            out["cagr"] = m.cagr;
            out["max_drawdown"] = m.maxDrawdown;
            out["annualized_volatility"] = m.annualVolatility;
            out["sharpe"] = m.sharpe;
            out["sortino"] = m.sortino;

            return out;

        },
        py::arg("equity"),
        py::arg("years"),
        py::arg("risk_free_rate") = 0.0,
        py::arg("periods_per_year") = 252
    );


}



