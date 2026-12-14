#include <drogon/drogon.h>
#include "solver.hpp"
#include <iostream>

int main() {
    std::cout << "Pokrecem Sarajevo Winter Engine na http://localhost:8080 ..." << std::endl;
    SarajevoSolver::ucitajOsmGraf("../data/sarajevo_osm.json");
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setDocumentRoot("../frontend/pub")
        .run();

    return 0;
}