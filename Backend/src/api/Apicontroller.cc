#include "ApiController.h"
#include "../../include/solver.hpp"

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
        item["iceRisk"] = SarajevoSolver::getrizikled(n.nadmorskaV, -3.0); // Simulacija na -3°C
        responseArray.append(item);
    }

    auto resp = HttpResponse::newHttpJsonResponse(responseArray);
    callback(resp);
}