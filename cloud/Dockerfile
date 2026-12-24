FROM golang:1.24-alpine AS build
WORKDIR /src
COPY go.mod go.sum* ./
RUN go mod download
COPY . .
RUN CGO_ENABLED=0 go build -o /cavet-cloud ./cmd/cavet-cloud

FROM alpine:3.21
COPY --from=build /cavet-cloud /usr/local/bin/cavet-cloud
EXPOSE 8080
ENTRYPOINT ["/usr/local/bin/cavet-cloud"]
