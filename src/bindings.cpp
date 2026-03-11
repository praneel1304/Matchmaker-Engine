#include <pybind11/pybind11.h>
#include <pybind11/stl.h> 
#include <pybind11/chrono.h> 
#include "matchmaker.hpp"

namespace py = pybind11;

PYBIND11_MODULE(matchmaker_engine, m) {
    m.doc() = "C++ Matchmaking Engine core"; // Module docstring

    //  the Player struct
    py::class_<Player>(m, "Player")
        .def(py::init<std::string, int, std::string>())
        .def_readwrite("id", &Player::id)
        .def_readwrite("mmr", &Player::mmr)
        .def_readwrite("region", &Player::region);

    //  the Match struct
    py::class_<Match>(m, "Match")
        .def(py::init<>())
        .def_readwrite("team1", &Match::team1)
        .def_readwrite("team2", &Match::team2);

    //  the MatchmakingEngine class
    py::class_<MatchmakingEngine>(m, "MatchmakingEngine")
        .def(py::init<>())
        .def("add_player", &MatchmakingEngine::add_player, 
             py::arg("id"), py::arg("mmr"), py::arg("region"),py::call_guard<py::gil_scoped_release>())
        .def("remove_player", &MatchmakingEngine::remove_player, 
             py::arg("id"),py::call_guard<py::gil_scoped_release>())
        .def("queue_size", &MatchmakingEngine::queue_size,py::call_guard<py::gil_scoped_release>())
        // release the Python GIL while C++ ,the C++ matchmaking logic doesn't block the entire Python interprete
        .def("find_matches", &MatchmakingEngine::find_matches, 
             py::arg("mmr_range") = 150, 
             py::call_guard<py::gil_scoped_release>()); 
}