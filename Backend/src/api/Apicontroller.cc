#include "Apicontroller.h"
#include "solver.hpp"

// GET /api/nodes
// Vraća listu fiksnih mjernih tačaka (senzora) u Sarajevu u JSON formatu,
// uključujući nadmorsku visinu, indeks smoga i izračunati rizik poledice.
void ApiController::getNodes(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback) {
    auto nodes = SarajevoSolver::getCvorovi();
    Json::Value responseArray(Json::arrayValue);

    for (const auto& n : nodes) {
        Json::Value item;
        item["id"] = n.id;
        item["name"] = n.ime;
        item["lat"] = n.geoduzina;
        item["lon"] = n.geosirina;
        item["elevation"] = n.nadmorskaV;
        item["smog"] = n.smogInd;
        item["iceRisk"] = SarajevoSolver::getrizikled(n.nadmorskaV, -3.0);
        responseArray.append(item);
    }

    auto resp = HttpResponse::newHttpJsonResponse(responseArray);
    callback(resp);
}

// POST /api/solve
// Prima JSON zahtjev sa stanicama (points), blokiranim zonama (blocked) i parametrima (params),
// prosljeđuje ga C++ solveru i vraća izračunate rute, markere, metrike i sažetak flote.
void ApiController::solve(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback) {
    auto jsonPtr = req->getJsonObject();
    if (!jsonPtr) {
        Json::Value err;
        err["status"] = "error";
        err["message"] = "Nevazeci JSON zahtjev";
        callback(HttpResponse::newHttpJsonResponse(err));
        return;
    }

    Json::Value result = SarajevoSolver::rijesiRutu(*jsonPtr);
    callback(HttpResponse::newHttpJsonResponse(result));
}