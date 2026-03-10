#include "controler.h"
#include "../state/repo.h"
#include "../state/state.h"
#include "../uci/engine.h"

#include <cstdlib>
#include <cstring>

HttpResponsePtr ChessController::jsonOk(const Json::Value &body)
{
    auto resp = HttpResponse::newHttpJsonResponse(body);
    resp->setStatusCode(k200OK);
    return resp;
}

HttpResponsePtr ChessController::jsonError(HttpStatusCode code,
                                           const std::string &message)
{
    Json::Value body;
    body["ok"] = false;
    body["error"] = message;

    auto resp = HttpResponse::newHttpJsonResponse(body);
    resp->setStatusCode(code);
    return resp;
}

bool ChessController::isUciMoveFormatValid(const std::string &move)
{
   if (move.size() != 4 && move.size() != 5)
   {
      return false;
   }
   if (move.size() == 5)
   {
     char p = move[4];
     if (!(p == 'q' || p == 'r' || p == 'b' || p == 'n'))
         return false;
   }

   auto fileOk = [](char c) 
   { 
      return c >= 'a' && c <= 'h'; 
   };
   auto rankOk = [](char c) 
   { 
      return c >= '1' && c <= '8'; 
   };

   if (!fileOk(move[0]) || !rankOk(move[1]) || !fileOk(move[2]) || !rankOk(move[3]))
   {
     return false;
   }

   return true;
}

std::string ChessController::getStockfishPath()
{
   const char *env = std::getenv("Stockfish/src/stockfish");
   if (env && std::strlen(env) > 0)
   {
      return env;
   }
}

std::string ChessController::gameStatusToString(int statusValue)
{
   auto status = static_cast<GameStatus>(statusValue);

   switch (status)
   {
   case GameStatus::Active:
      return "active";
   case GameStatus::UserGaveUp:
      return "user_gave_up";
   case GameStatus::Finished:
      return "finished";
   }

   return "unknown";
}

void ChessController::startGame(
    const HttpRequestPtr& req,
    std::function<void(const HttpResponsePtr& )>&& callback)
{
   const auto json = req->getJsonObject();

   std::string playerColor = "white";
   int moveTimeMs = 300;

   if (json)
   {
      if ((*json).isMember("playerColor"))
         playerColor = (*json)["playerColor"].asString();

      if ((*json).isMember("moveTimeMs"))
         moveTimeMs = (*json)["moveTimeMs"].asInt();
   }

   if (playerColor != "white" && playerColor != "black")
   {
      callback(jsonError(k400BadRequest,
                        "playerColor must be white or black"));
      return;
   }

   try
   {
      GameState game;
      game.gameId = drogon::utils::getUuid();
      game.playerColor = playerColor;
      game.engineColor = (playerColor == "white") ? "black" : "white";
      game.status = GameStatus::Active;
      game.result = "in_progress";
      game.engine = std::make_unique<UciEngine>(getStockfishPath());

      game.engine->start();
      game.engine->setOption("Threads", "1");
      game.engine->setOption("Hash", "64");
      game.engine->newGame();

      Json::Value body;
      body["ok"] = true;
      body["message"] = "Game started";
      body["gameId"] = game.gameId;
      body["playerColor"] = game.playerColor;
      body["engineColor"] = game.engineColor;
      body["status"] = "active";

      if (playerColor == "black")
      {
         game.engine->setPositionStartpos(game.moves);
         const auto engineMove = game.engine->bestMoveByMoveTime(moveTimeMs);
         game.moves.push_back(engineMove);
         body["engineMove"] = engineMove;
      }

      GameRepository::instance().create(std::move(game));
      callback(jsonOk(body));
    }
    catch (const std::exception &e)
    {
        callback(jsonError(k500InternalServerError, e.what()));
    }
}

void ChessController::getMove(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback)
{
    const auto json = req->getJsonObject();
    if (!json)
    {
        callback(jsonError(k400BadRequest, "JSON body is required"));
        return;
    }

    const auto gameId = (*json).get("gameId", "").asString();
    const auto userMove = (*json).get("move", "").asString();
    const int moveTimeMs = (*json).get("moveTimeMs", 300).asInt();

    if (gameId.empty() || userMove.empty())
    {
        callback(jsonError(k400BadRequest, "gameId and move are required"));
        return;
    }

    if (!isUciMoveFormatValid(userMove))
    {
        callback(jsonError(k400BadRequest, "move must be valid UCI move"));
        return;
    }

    auto *game = GameRepository::instance().find(gameId);
    if (!game)
    {
        callback(jsonError(k404NotFound, "game not found"));
        return;
    }

    if (game->status != GameStatus::Active)
    {
        callback(jsonError(k409Conflict, "game is not active"));
        return;
    }

    try
    {
        game->moves.push_back(userMove);
        game->engine->setPositionStartpos(game->moves);

        const auto bestMove = game->engine->bestMoveByMoveTime(moveTimeMs);

        Json::Value body;
        body["ok"] = true;
        body["message"] = "Move accepted";
        body["gameId"] = game->gameId;
        body["userMove"] = userMove;
        body["bestMove"] = bestMove;

        if (bestMove == "(none)" || bestMove.empty())
        {
            game->status = GameStatus::Finished;
            game->result = "no_legal_moves_for_engine";
            body["status"] = "finished";
            body["result"] = game->result;
            callback(jsonOk(body));
            return;
        }

        game->moves.push_back(bestMove);
        body["status"] = "active";
        body["result"] = game->result;

        Json::Value moves(Json::arrayValue);
        for (const auto &m : game->moves)
        {
            moves.append(m);
        }
        body["moves"] = moves;
        body["moveCount"] = static_cast<Json::UInt64>(game->moves.size());

        callback(jsonOk(body));
    }
    catch (const std::exception &e)
    {
        callback(jsonError(k500InternalServerError, e.what()));
    }
}

void ChessController::giveUp(
    const HttpRequestPtr &req,
    std::function<void(const HttpResponsePtr &)> &&callback)
{
    const auto json = req->getJsonObject();
    if (!json)
    {
        callback(jsonError(k400BadRequest, "JSON body is required"));
        return;
    }

    const auto gameId = (*json).get("gameId", "").asString();
    if (gameId.empty())
    {
        callback(jsonError(k400BadRequest, "gameId is required"));
        return;
    }

    auto *game = GameRepository::instance().find(gameId);
    if (!game)
    {
        callback(jsonError(k404NotFound, "game not found"));
        return;
    }

    game->status = GameStatus::UserGaveUp;
    game->result = "user_gave_up";

    if (game->engine)
    {
        game->engine->stop();
        game->engine.reset();
    }

    Json::Value body;
    body["ok"] = true;
    body["message"] = "User gave up";
    body["gameId"] = game->gameId;
    body["status"] = "user_gave_up";
    body["result"] = game->result;

    callback(jsonOk(body));
}

void ChessController::getState(
    const HttpRequestPtr &,
    std::function<void(const HttpResponsePtr &)> &&callback,
    std::string gameId)
{
    auto *game = GameRepository::instance().find(gameId);
    if (!game)
    {
        callback(jsonError(k404NotFound, "game not found"));
        return;
    }

    Json::Value body;
    body["ok"] = true;
    body["gameId"] = game->gameId;
    body["playerColor"] = game->playerColor;
    body["engineColor"] = game->engineColor;
    body["status"] = gameStatusToString(static_cast<int>(game->status));
    body["result"] = game->result;

    Json::Value moves(Json::arrayValue);
    for (const auto &m : game->moves)
    {
        moves.append(m);
    }
    body["moves"] = moves;
    body["moveCount"] = static_cast<Json::UInt64>(game->moves.size());

    callback(jsonOk(body));
}

void ChessController::health(
    const HttpRequestPtr &,
    std::function<void(const HttpResponsePtr &)> &&callback)
{
    Json::Value body;
    body["ok"] = true;
    body["service"] = "chess-backend";
    body["status"] = "up";
    body["gamesCount"] = static_cast<Json::UInt64>(GameRepository::instance().size());

    callback(jsonOk(body));
}
