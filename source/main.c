#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/stat.h>

#define SOC_ALIGN       0x1000
#define SOC_BUFFERSIZE  0x100000
#define PORT            8080
#define RECV_BUF_SIZE   16384

static u32 *SOC_buffer = NULL;

// HTMLアップロード画面（スマホ・PCのブラウザに表示される）
const char *HTML_PAGE =
"HTTP/1.1 200 OK\r\n"
"Content-Type: text/html; charset=utf-8\r\n"
"Connection: close\r\n\r\n"
"<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>3DS WebDrop</title>"
"<style>"
"body{font-family:sans-serif;background:#121212;color:#fff;text-align:center;padding:20px;}"
".box{background:#1e1e1e;padding:20px;border-radius:12px;max-width:420px;margin:auto;box-shadow:0 4px 12px rgba(0,0,0,0.5);}"
"h1{color:#00e5ff;font-size:22px;}"
"input[type=file],select,button{width:100%;margin:10px 0;padding:12px;border-radius:8px;border:none;font-size:16px;}"
"button{background:#00e5ff;color:#000;font-weight:bold;cursor:pointer;}"
"button:active{background:#00b8d4;}"
"</style></head><body><div class='box'>"
"<h1>3DS WebDrop</h1>"
"<p>3DSのSDカードへ直接ファイルを送信します</p>"
"<form method='POST' action='/upload' enctype='multipart/form-data'>"
"<select name='dir'>"
"<option value='/cias/'>保存先: /cias/ (CIAインストール用)</option>"
"<option value='/3ds/'>保存先: /3ds/ (3DSXアプリ用)</option>"
"<option value='/'>保存先: / (SDカード直下)</option>"
"</select>"
"<input type='file' name='file' required>"
"<button type='submit'>3DSへ送信開始</button>"
"</form></div></body></html>";

const char *HTML_DONE =
"HTTP/1.1 200 OK\r\n"
"Content-Type: text/html; charset=utf-8\r\n"
"Connection: close\r\n\r\n"
"<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
"<body style='font-family:sans-serif;background:#121212;color:#00e5ff;text-align:center;padding:40px;'>"
"<h2>転送完了！</h2><p style='color:#fff;'>SDカードに保存されました。</p>"
"<a href='/' style='color:#00e5ff;'>続けて別のファイルを送る</a></body></html>";

// メモリ内パターン検索
char* memmem_custom(char* haystack, size_t hlen, const char* needle, size_t nlen) {
    if (nlen == 0 || hlen < nlen) return NULL;
    for (size_t i = 0; i <= hlen - nlen; i++) {
        if (memcmp(haystack + i, needle, nlen) == 0) return haystack + i;
    }
    return NULL;
}

int main(int argc, char **argv) {
    gfxInitDefault();
    PrintConsole topScreen, bottomScreen;
    consoleInit(GFX_TOP, &topScreen);
    consoleInit(GFX_BOTTOM, &bottomScreen);

    // フォルダ作成（存在しない場合）
    mkdir("sdmc:/cias", 0777);
    mkdir("sdmc:/3ds", 0777);

    // ネットワーク初期化
    SOC_buffer = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    socInit(SOC_buffer, SOC_BUFFERSIZE);

    int server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = gethostid();

    bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_fd, 5);
    fcntl(server_fd, F_SETFL, fcntl(server_fd, F_GETFL, 0) | O_NONBLOCK);

    // 上画面UI
    consoleSelect(&topScreen);
    printf("\x1b[2;2H==========================================");
    printf("\x1b[3;2H       3DS WebDrop v1.0 (Wi-Fi転送)       ");
    printf("\x1b[4;2H==========================================");
    printf("\x1b[6;2HスマホやPCのブラウザで以下のURLを開いてね:");
    printf("\x1b[8;4H\x1b[36mhttp://%s:%d\x1b[0m", inet_ntoa(server_addr.sin_addr), PORT);
    printf("\x1b[11;2H[STARTボタン] でアプリを終了");

    // 下画面ログ
    consoleSelect(&bottomScreen);
    printf("待機中... ブラウザからのアクセスを待っています。\n");

    char *buf = (char*)malloc(RECV_BUF_SIZE);

    while (aptMainLoop()) {
        gspWaitForVBlank();
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;

        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_len);

        if (client_fd >= 0) {
            int r = recv(client_fd, buf, RECV_BUF_SIZE - 1, 0);
            if (r > 0) {
                buf[r] = '\0';
                if (strncmp(buf, "GET ", 4) == 0) {
                    send(client_fd, HTML_PAGE, strlen(HTML_PAGE), 0);
                } else if (strncmp(buf, "POST /upload", 12) == 0) {
                    printf("受信開始...\n");
                    // 保存先ディレクトリ抽出
                    char save_dir[32] = "/cias/";
                    char *dir_ptr = strstr(buf, "name=\"dir\"\r\n\r\n");
                    if (dir_ptr) {
                        dir_ptr += 14;
                        if (strncmp(dir_ptr, "/3ds/", 5) == 0) strcpy(save_dir, "/3ds/");
                        else if (strncmp(dir_ptr, "/", 1) == 0 && dir_ptr[1] == '\r') strcpy(save_dir, "/");
                    }

                    // ファイル名抽出
                    char filename[128] = "uploaded_file.bin";
                    char *fn_ptr = strstr(buf, "filename=\"");
                    if (fn_ptr) {
                        fn_ptr += 10;
                        char *fn_end = strchr(fn_ptr, '"');
                        if (fn_end && (fn_end - fn_ptr) < 120) {
                            strncpy(filename, fn_ptr, fn_end - fn_ptr);
                            filename[fn_end - fn_ptr] = '\0';
                        }
                    }

                    // 境界線（boundary）取得
                    char boundary[128] = {0};
                    char *b_ptr = strstr(buf, "boundary=");
                    if (b_ptr) {
                        b_ptr += 9;
                        char *b_end = strstr(b_ptr, "\r\n");
                        if (b_end && (b_end - b_ptr) < 120) {
                            strcpy(boundary, "\r\n--");
                            strncat(boundary, b_ptr, b_end - b_ptr);
                        }
                    }

                    char filepath[256];
                    snprintf(filepath, sizeof(filepath), "sdmc:%s%s", save_dir, filename);
                    printf("保存先: %s\n", filepath);

                    FILE *fp = fopen(filepath, "wb");
                    if (fp) {
                        // ヘッダ終端(\r\n\r\n)を探してファイル本体開始位置を特定
                        char *body_start = memmem_custom(buf, r, "filename=\"", 10);
                        if (body_start) body_start = memmem_custom(body_start, r - (body_start - buf), "\r\n\r\n", 4);

                        size_t total_written = 0;
                        if (body_start) {
                            body_start += 4;
                            size_t initial_len = r - (body_start - buf);
                            char *end_b = memmem_custom(body_start, initial_len, boundary, strlen(boundary));
                            if (end_b) {
                                fwrite(body_start, 1, end_b - body_start, fp);
                                total_written += (end_b - body_start);
                            } else {
                                fwrite(body_start, 1, initial_len, fp);
                                total_written += initial_len;
                                while ((r = recv(client_fd, buf, RECV_BUF_SIZE, 0)) > 0) {
                                    end_b = memmem_custom(buf, r, boundary, strlen(boundary));
                                    if (end_b) {
                                        fwrite(buf, 1, end_b - buf, fp);
                                        total_written += (end_b - buf);
                                        break;
                                    }
                                    fwrite(buf, 1, r, fp);
                                    total_written += r;
                                }
                            }
                        }
                        fclose(fp);
                        printf("\x1b[32m完了! (%zu bytes)\x1b[0m\n", total_written);
                    }
                    send(client_fd, HTML_DONE, strlen(HTML_DONE), 0);
                }
            }
            close(client_fd);
        }
    }

    free(buf);
    close(server_fd);
    socExit();
    free(SOC_buffer);
    gfxExit();
    return 0;
}
