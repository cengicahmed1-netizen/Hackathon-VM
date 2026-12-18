#pragma once
#include <drogon/HttpController.h>

using namespace drogon;

// Drogon HTTP kontroler koji definiše REST API rute za komunikaciju sa frontendom
class ApiController : public drogon::HttpController<ApiController> {
public:
    // Registracija API endpointa
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ApiController::solve, "/api/solve", Post);     // Računanje ruta, raspodjela flote i blokade
    ADD_METHOD_TO(ApiController::getNodes, "/api/nodes", Get);   // Dohvat fiksnih mjernih tačaka (smog, visina, led)
    METHOD_LIST_END

    // Handleri za definisane rute
    void solve(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
    void getNodes(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
};