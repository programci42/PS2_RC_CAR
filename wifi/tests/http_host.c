/* Host driver for tests/http.c (the EE build runs it inside physical_protocol). */
unsigned wifi_language = 1;
int http_test(void);
int main(void) { return http_test(); }
