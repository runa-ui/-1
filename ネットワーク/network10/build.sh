#!/bin/sh
# C++17: compile timers, async chat server, and unchanged lesson09 client.
set -eu
cd "$(dirname "$0")"
BOOST_INC="$(printenv BOOST_INCLUDE_DIR || true)"
if [ -z "$BOOST_INC" ]; then
  for candidate in ./include /opt/homebrew/include /usr/local/include /usr/include; do
    if [ -f "$candidate/boost/asio.hpp" ]; then
      BOOST_INC="$candidate"
      break
    fi
  done
fi
if [ -z "$BOOST_INC" ] || [ ! -f "$BOOST_INC/boost/asio.hpp" ]; then
  echo "Boost.Asio not found. Install Boost or set BOOST_INCLUDE_DIR." >&2
  exit 1
fi
CXX="$(printenv CXX || echo c++)"
"$CXX" -std=c++17 -Wall -Wextra -pthread -DBOOST_ERROR_CODE_HEADER_ONLY -I"$BOOST_INC" timer-sync.cpp -o timer-sync
"$CXX" -std=c++17 -Wall -Wextra -pthread -DBOOST_ERROR_CODE_HEADER_ONLY -I"$BOOST_INC" timer-async.cpp -o timer-async
"$CXX" -std=c++17 -Wall -Wextra -pthread -DBOOST_ERROR_CODE_HEADER_ONLY -I"$BOOST_INC" chat-server10-asio.cpp -o chat-server10-asio
if [ -f ../../../network09/chat-client09.cpp ]; then
  "$CXX" -std=c++17 -Wall -Wextra -pthread ../network09/chat-client09.cpp -o chat-client10
else
  echo "Note: class09 client source not found; server comparison unavailable." >&2
fi
echo "Build complete."
