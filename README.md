# chatd

A small chat service in C++20. Users identify with an email address or phone number.

## Build
```
cmake -S . -B build
cmake --build build
```

## Run
```
./build/chat_server 5555
./build/chat_client 127.0.0.1 5555
```

Client commands:
```
LOGIN <email-or-phone>
MSG <recipient> <text>
```

## Roadmap
1. [x] TCP server + terminal client, routing by identifier
2. [ ] Accounts in SQLite + one-time-code verification
3. [ ] Real email (SMTP) / SMS delivery of codes
4. [ ] Message history, offline delivery, group chats
5. [ ] TLS, rate limiting
