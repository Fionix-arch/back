#include <drogon/HttpController.h>

using namespace drogon;

class ChessController: public drogon::HttpController<ChessController>
{
private:
   static HttpResponsePtr jsonOk(const Json::Value&body);
   static HttpResponsePtr jsonError(HttpStatusCode code, const std::string& message);
   static bool isUciMoveFormatValid(const std::string &move);
   static std::string getStockfishPath();
   static std::string gameStatusToString(int statusValue);

public:
   METHOD_LIST_BEGIN
   ADD_METHOD_TO(ChessController::startGame, "/api/game/start", Post);
   ADD_METHOD_TO(ChessController::getMove, "/api/game/move", Post);
   ADD_METHOD_TO(ChessController::giveUp, "/api/game/give-up", Post);
   ADD_METHOD_TO(ChessController::getState, "/api/game/{1}/state", Get);
   ADD_METHOD_TO(ChessController::health, "/api/game/health", Get);
   METHOD_LIST_END

   void startGame(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
   void getMove(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
   void giveUp(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);
   void getState(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback, std::string gameId);
   void health(const HttpRequestPtr& req, std::function<void(const HttpResponsePtr&)>&& callback);

};
