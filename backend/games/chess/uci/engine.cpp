#include "engine.h"

#include <array>
#include <cstdio>
#include <sstream>
#include <stdexcept>

UciEngine::UciEngine(std::string enginePath): enginePath_(std::move(enginePath)) {}

UciEngine::~UciEngine()
{
   stop();
}

void UciEngine::start()
{
   if (started_)
      return;

   pipe_ = popen(enginePath_.c_str(), "r+");
   if(!pipe_)
   {
      throw std::runtime_error("Failed to start Stockfish");
   }

   started_ = true;

   send("uci");
   waitForExact("uciok");

   send("isready");
   waitForExact("readyok");
}

void UciEngine::stop()
{
   if (!started_)
      return;

   send("quit");
   pclose(pipe_);
   pipe_ = nullptr;
   started_ = false;
}

void UciEngine::newGame()
{
   ensureStarted();
   send("ucinewgame");
   send("isready");
   waitForExact("readyok");
}

void UciEngine::setOption(const std::string& name, const std::string& value)
{
   ensureStarted();
   send("setoption name " + name + " value " + value);
}

void UciEngine::setPositionStartpos(const std::vector<std::string>& moves)
{
   ensureStarted();

   std::ostringstream oss;
   oss << "position startpos";

   if (!moves.empty())
   {
      oss << " moves";
      for (const auto& m : moves)
      {
         oss << ' ' << m;
      }
   }

   send(oss.str());
}

std::string UciEngine::bestMoveByMoveTime(int ms)
{
   ensureStarted();
   send("go movetime " + std::to_string(ms));
   return waitBestMove();
}

void UciEngine::ensureStarted() const
{
   if (!started_ || !pipe_)
   {
      throw std::runtime_error("UCI engine is not started");
   }
}

void UciEngine::send(const std::string &cmd)
{
   ensureStarted();
   std::fprintf(pipe_, "%s\n", cmd.c_str());
   std::fflush(pipe_);
}

std::string UciEngine::readLine()
{
   ensureStarted();

   std::array<char, 5000> buffer{};
   if(!std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe_))
   {
      throw std::runtime_error("Failed to read engine output");
   }

   std::string line(buffer.data());
   while(!line.empty() && (line.back() == '\n' || line.back() == '\r'))
   {
      line.pop_back();
   }
   return line;
}

void UciEngine::waitForExact(const std::string &token)
{
   while(true)
   {
      auto line = readLine();
      if(line == token)
      {
         return;
      }
   }
}

std::string UciEngine::waitBestMove()
{
   while(true)
   {
      const auto line = readLine();
      if(line.rfind("bestmove ", 0) == 0)
      {
         std::istringstream iss(line);
         std::string tag;
         std::string move;
         iss >> tag >> move;
         return move;
      }
   }
}
