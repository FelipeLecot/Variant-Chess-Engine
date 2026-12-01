FROM alpine:3.20 AS builder
RUN apk add --no-cache build-base
WORKDIR /app

ARG VARIANT=six
COPY Makefile VERSION ./
COPY src ./src
COPY vendor ./vendor

RUN make server VARIANT=$VARIANT \
    && cp bin/engine-$VARIANT-server /app/engine_server

FROM alpine:3.20 AS runtime
WORKDIR /app
COPY --from=builder /app/engine_server /app/engine_server

ENV APP_HOST=0.0.0.0
ENV APP_PORT=4000
EXPOSE 4000
CMD ["/app/engine_server"]
