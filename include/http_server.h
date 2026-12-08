#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

/**
 * Starts the lightweight C HTTP server on `port`, serving static files
 * from `public_dir` and exposing `/api/health` and `/api/evaluate`.
 * Blocks until interrupted. Returns 0 on clean shutdown, non-zero on error.
 */
int http_server_start(int port, const char *public_dir);

#endif /* HTTP_SERVER_H */
