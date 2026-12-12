#include <pybind11/pybind11.h>

PYBIND11_MODULE(_engine, m) {
    m.doc() = "Qant C++ backtesting engine";
    m.def("add", [](int a, int b) { return a + b; });
}