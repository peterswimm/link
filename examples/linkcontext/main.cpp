/* Copyright 2026, toilville. All rights reserved.
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// LinkContext — report Link session state as JSON lines.
//
// A desktop mapping bridge wants to know more than which window has focus. Is
// the set running? At what tempo? Whether a control surface should be in
// "playing" or "stopped" bindings is a transport question, and Link already
// knows the answer for every application in the session.
//
// This joins a Link session as a passive peer and prints one JSON object per
// line whenever something a mapping would care about changes:
//
//   {"type":"transport","playing":true,"tempo":120.00,"peers":1,"beat":8.00,"phase":0.00}
//
// Pipe it into whatever holds the mapping. It never commits a session state, so
// it cannot disturb the tempo or transport of anything else in the session.

#include <ableton/Link.hpp>

#include <atomic>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>

namespace
{

std::atomic<bool> gRunning{true};

void handleSignal(int)
{
  gRunning = false;
}

struct Options
{
  std::chrono::milliseconds interval{100};
  double quantum{4.0};
  // Tempo drifts by tiny amounts as peers negotiate; only a change a musician
  // would notice is worth a line of output.
  double tempoEpsilon{0.01};
  bool everyTick{false};
};

struct Snapshot
{
  bool playing{false};
  double tempo{0.0};
  std::size_t peers{0};
};

bool differs(const Snapshot& a, const Snapshot& b, double tempoEpsilon)
{
  return a.playing != b.playing || a.peers != b.peers
         || std::fabs(a.tempo - b.tempo) > tempoEpsilon;
}

void print(const Snapshot& snapshot, double beat, double phase)
{
  std::cout << std::fixed << std::setprecision(2)
            << "{\"type\":\"transport\",\"playing\":"
            << (snapshot.playing ? "true" : "false") << ",\"tempo\":" << snapshot.tempo
            << ",\"peers\":" << snapshot.peers << ",\"beat\":" << beat
            << ",\"phase\":" << phase << "}" << std::endl;
}

bool parseArguments(int argc, char** argv, Options& options)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string argument{argv[i]};
    const bool hasValue = i + 1 < argc;

    if (argument == "--interval-ms" && hasValue)
    {
      options.interval = std::chrono::milliseconds{std::atoi(argv[++i])};
    }
    else if (argument == "--quantum" && hasValue)
    {
      options.quantum = std::atof(argv[++i]);
    }
    else if (argument == "--tempo-epsilon" && hasValue)
    {
      options.tempoEpsilon = std::atof(argv[++i]);
    }
    else if (argument == "--every-tick")
    {
      options.everyTick = true;
    }
    else
    {
      std::cerr
        << "usage: " << argv[0]
        << " [--interval-ms N] [--quantum N] [--tempo-epsilon N] [--every-tick]\n";
      return false;
    }
  }

  if (options.interval.count() <= 0 || options.quantum <= 0.0)
  {
    std::cerr << "interval and quantum must be positive\n";
    return false;
  }

  return true;
}

} // namespace

int main(int argc, char** argv)
{
  Options options;
  if (!parseArguments(argc, argv, options))
  {
    return 1;
  }

  std::signal(SIGINT, handleSignal);
  std::signal(SIGTERM, handleSignal);

  ableton::Link link{120.0};
  link.enable(true);
  // Without this, isPlaying() never reflects what the rest of the session does.
  link.enableStartStopSync(true);

  Snapshot last;
  bool first = true;

  while (gRunning)
  {
    const auto state = link.captureAppSessionState();
    const auto time = link.clock().micros();

    Snapshot now;
    now.playing = state.isPlaying();
    now.tempo = state.tempo();
    now.peers = link.numPeers();

    if (first || options.everyTick || differs(now, last, options.tempoEpsilon))
    {
      print(now,
            state.beatAtTime(time, options.quantum),
            state.phaseAtTime(time, options.quantum));
      last = now;
      first = false;
    }

    std::this_thread::sleep_for(options.interval);
  }

  return 0;
}
