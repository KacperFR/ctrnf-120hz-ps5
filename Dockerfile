FROM ubuntu:24.04

RUN apt-get update && apt-get install -y \
    clang-18 \
    lld-18 \
    make \
    wget \
    unzip \
    python3 \
    python3-pyelftools \
    && rm -rf /var/lib/apt/lists/*

RUN wget -q https://github.com/ps5-payload-dev/sdk/releases/latest/download/ps5-payload-sdk.zip \
    && unzip -q -d /opt ps5-payload-sdk.zip \
    && rm -f ps5-payload-sdk.zip

ENV PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
ENV PATH="/opt/ps5-payload-sdk/bin:${PATH}"

WORKDIR /workspace
COPY . /workspace

RUN make homebrew
