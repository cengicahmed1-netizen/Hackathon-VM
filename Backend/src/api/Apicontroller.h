#pragma once
#include <drogon/HttpController.h>

using namespace drogon;

class ApiController : public drogon::HttpController<ApiController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(ApiController::getNodes, "/api/nodes", Get);
    METHOD_LIST_END

    void getNodes(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
};