#include <drogon/HttpAppFramework.h>
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <drogon/HttpTypes.h>
#include <drogon/drogon.h>
#include <drogon/utils/coroutine.h>
#include <string>

static void addCors(const drogon::HttpResponsePtr &resp)
{
    resp->addHeader("Access-Control-Allow-Origin", "http://localhost:5173");
    resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
    resp->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    resp->addHeader("Access-Control-Max-Age", "86400");
}

int main()
{
   drogon::app().loadConfigFile("config.json");

   drogon::app().registerHandler(
    "/add_users",
    [](const drogon::HttpRequestPtr&, std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k200OK);
        addCors(resp);
        callback(resp);
    },
    {drogon::Options});


   drogon::app().registerHandler(
    "/get_users",
    [](const drogon::HttpRequestPtr&, std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k200OK);
        addCors(resp);
        callback(resp);
    },
    {drogon::Options});

   drogon::app().registerHandler(
    "/add_users/add_name",
    [](const drogon::HttpRequestPtr&, std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setStatusCode(drogon::k200OK);
        addCors(resp);
        callback(resp);
    },
    {drogon::Options});



   drogon::app().registerHandler("/add_users",
         [](drogon::HttpRequestPtr req) -> drogon::Task<drogon::HttpResponsePtr>
         {
            auto client = drogon::app().getDbClient("db");
            
            auto res = co_await client->execSqlCoro(
                  "INSERT INTO users DEFAULT VALUES RETURNING id"
                  );
            int id = res[0]["id"].as<int>();
            Json::Value json;
            json["id"] = id;
            auto resp = drogon::HttpResponse::newHttpJsonResponse(json);
            resp->addHeader("Access-Control-Allow-Origin", "http://localhost:5173");
            resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
            resp->addHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");

            co_return resp;
         },
         {drogon::Post}); 

   drogon::app().registerHandler("/get_users",
         [](drogon::HttpRequestPtr req) -> drogon::Task<drogon::HttpResponsePtr>
         {
            auto json = req->getJsonObject();
            if (!json || !(*json).isMember("id"))
            {
               auto resp = drogon::HttpResponse::newHttpResponse();
               resp->setStatusCode(drogon::k400BadRequest);
               co_return resp;
            }

            int id_user = std::stoi((*json)["id"].asString());
            auto client = drogon::app().getDbClient("db");

            auto res = co_await client->execSqlCoro(
               R"(
                  SELECT EXISTS (
                     SELECT 1
                     FROM users
                     WHERE id = $1::int
                  ) AS user_exists;
               )",
               id_user
            );

            bool exist = res[0]["user_exists"].as<bool>();

            auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setStatusCode(exist ? drogon::k200OK : drogon::k404NotFound);
            resp->addHeader("Access-Control-Allow-Origin", "http://localhost:5173");
            resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
            resp->addHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");

            co_return resp;
         },
         {drogon::Post});

   drogon::app().registerHandler("/add_users/add_name",
         [](drogon::HttpRequestPtr req
            ) -> drogon::Task<drogon::HttpResponsePtr> 
         {
            auto getName = req->getJsonObject();

            int userId = std::stoi((*getName)["id"].asString());
            std::string userName = (*getName)["name"].asString();

            auto client = drogon::app().getDbClient("db");

            co_await client->execSqlCoro(
                  "UPDATE users SET name = $1 WHERE id = $2::int",
                  userName,
                  userId
                  );
            auto resp = drogon::HttpResponse::newHttpResponse();
            resp->setBody("ok");

            resp->addHeader("Access-Control-Allow-Origin", "http://localhost:5173");
            resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
            resp->addHeader("Access-Control-Allow-Methods", "POST, GET, OPTIONS");
            co_return resp;
         },
         {drogon::Post});   

   drogon::app().run();
}
