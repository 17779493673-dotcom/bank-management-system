FROM alpine:latest

RUN apk add --no-cache g++ musl-dev

WORKDIR /app
COPY bank_gui.cpp .

RUN g++ -std=c++17 -O2 bank_gui.cpp -o bank_gui

EXPOSE 8080

CMD ["./bank_gui"]
