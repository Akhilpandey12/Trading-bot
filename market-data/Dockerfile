FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

# Install dependencies
RUN apt-get update && \
    apt-get install -y --no-install-recommends \
      build-essential cmake git curl \
      libboost-all-dev libssl-dev ca-certificates && \
    rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Get nlohmann/json single header so code can #include <nlohmann/json.hpp>
RUN mkdir -p include && \
    curl -sSL https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp -o include/nlohmann/json.hpp

# Copy source
COPY . /app

# Make a build dir and build
RUN mkdir -p build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release -D CMAKE_CXX_FLAGS="-O2" && cmake --build . -- -j

# Run binary
CMD ["/app/build/market-data"]
