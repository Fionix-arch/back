#include <drogon/HttpAppFramework.h>
#include <drogon/HttpController.h>
#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <drogon/HttpTypes.h>
#include <drogon/drogon.h>
#include <drogon/utils/coroutine.h>
#include <functional>
#include <json/value.h>
#include <stdexcept>
#include <string>

class ChatAPI: public drogon::HttpController<ChatAPI>
{
private:
      drogon::orm::DbClientPtr client() const
      {
         return drogon::app().getDbClient("db");
      }

      static void addCors(const drogon::HttpResponsePtr &resp)
      {
          resp->addHeader("Access-Control-Allow-Origin", "http://localhost:5173");
          resp->addHeader("Access-Control-Allow-Headers", "Content-Type");
          resp->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
          resp->addHeader("Access-Control-Max-Age", "86400");
      }

public:
   METHOD_LIST_BEGIN
   ADD_METHOD_TO(ChatAPI::addMessage, "/chat", drogon::Post);
   ADD_METHOD_TO(ChatAPI::getMessage, "/chat/{1}", drogon::Get);
   ADD_METHOD_TO(ChatAPI::CorsResponse, "/chat", drogon::Options);
   ADD_METHOD_TO(ChatAPI::CorsResponseWithP, "/chat/{1}", drogon::Options);
   METHOD_LIST_END

   drogon::Task<drogon::HttpResponsePtr> addMessage( drogon::HttpRequestPtr req)
   {
      auto json_message = req->getJsonObject();
      int user_id;
      std::string message;
      try {
         if(json_message) 
         {
            user_id = std::stoi((*json_message)["id"].asString());
            message = (*json_message)["message"].asString();
         }
         else {
            throw std::invalid_argument("send message");
         }
      } catch (const std::exception& e) {
         Json::Value err;
         err["error"] = e.what();
         co_return drogon::HttpResponse::newHttpJsonResponse(err); 
      }

      co_await client()->execSqlCoro(
            "INSERT INTO messages (message, user_id) VALUES ($1, $2::int)",
            message,
            user_id
            );

      Json::Value res;
      res["status"] = "ok";

      auto resp = drogon::HttpResponse::newHttpJsonResponse(res);
      addCors(resp);

      co_return resp;
   }

   drogon::Task<drogon::HttpResponsePtr> getMessage(drogon::HttpRequestPtr req, int message_id)
   {

      Json::Value res_message;

      auto message = co_await client()->execSqlCoro(
            R"(
            SELECT
               users.name,
               messages.message,
               messages.created_at
            FROM messages JOIN users ON messages.user_id = users.id
            WHERE messages.id = $1::int;
            )",
            message_id
         );
      
      if (message.empty())
      {
         Json::Value err;
         err["error"] = "message not found";
         auto resp = drogon::HttpResponse::newHttpJsonResponse(err);
         resp->setStatusCode(drogon::k404NotFound);
         addCors(resp);
         co_return resp;
      }

      for(const auto& row: message)
      {
         for(auto it = row.begin(); it != row.end(); ++it)
         {
            res_message[it->name()] = it->as<std::string>(); 
         }
      }
      auto resp = drogon::HttpResponse::newHttpJsonResponse(res_message);
      addCors(resp);
      co_return resp;
   }
   drogon::Task<drogon::HttpResponsePtr> CorsResponse(drogon::HttpRequestPtr)
   {
      auto resp = drogon::HttpResponse::newHttpResponse();
      resp->setStatusCode(drogon::k200OK);
      addCors(resp);
      co_return resp;
   }

   drogon::Task<drogon::HttpResponsePtr> CorsResponseWithP(drogon::HttpRequestPtr, int message_id)
   {
      auto resp = drogon::HttpResponse::newHttpResponse();
      resp->setStatusCode(drogon::k200OK);
      addCors(resp);
      co_return resp;
   }
};

int main() {
   drogon::app().loadConfigFile("config.json").run();
}
