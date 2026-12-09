FROM alpine:3.20

RUN mkdir -p /shared

COPY entrypoint.sh /usr/local/bin/entrypoint.sh
RUN chmod +x /usr/local/bin/entrypoint.sh

VOLUME ["/shared"]

ENTRYPOINT ["/usr/local/bin/entrypoint.sh"]
