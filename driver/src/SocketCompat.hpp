// A connection that the other side has closed must not end the program: on Linux and
// macOS writing to it raises SIGPIPE, which does that. Our own programs ignore the
// signal, but the drivers live inside other people's programs, where a handler for the
// whole process is not ours to set. So each socket is told, or each send.
//
// By matthart, from a fork of this project's forerunner
// (https://github.com/matthart/RSR200-Toolkit, commit f88fd50); see docs/origins.md.
// Include it after the system's socket headers.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace rsr200 {

#ifdef MSG_NOSIGNAL
constexpr int SEND_FLAGS = MSG_NOSIGNAL; // Linux: with each send
#else
constexpr int SEND_FLAGS = 0;
#endif

// macOS: once for each socket, right after it is made or accepted
template <class Socket>
inline void noSigPipe(Socket s)
{
#ifdef SO_NOSIGPIPE
    int yes = 1;
    ::setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));
#else
    (void)s;
#endif
}

} // namespace rsr200
