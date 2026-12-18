#include <drogon/drogon.h>
#include "solver.hpp"
#include <iostream>

// Ulazna tačka aplikacije: učitava OSM graf u memoriju i pokreće Drogon HTTP server
int main() {
    std::cout << "Pokrecem Sarajevo Winter Engine na http://localhost:8080 ..." << std::endl;

    // Učitavanje cestovne mreže Sarajeva prije primanja zahtjeva
    SarajevoSolver::ucitajOsmGraf("../data/sarajevo_osm.json");

    // Pokretanje servera na portu 8080 i serviranje statičkih frontend fajlova
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setDocumentRoot("../frontend/pub")
        .run();

    return 0;
}