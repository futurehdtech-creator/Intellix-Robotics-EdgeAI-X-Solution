/*******************************************************************************
 * eazyai_helper_socket.cpp
 *
 * History:
 *  2025/07/16  - [Qiangqiang Zhang] created
 *
 * Copyright (C) 2025 Ambarella International LP
 *
 * This file and its contents ("Software") are protected by intellectual
 * property rights including, without limitation, U.S. and/or foreign
 * copyrights. This Software is also the confidential and proprietary
 * information of Ambarella International LP and its licensors. You may not use, reproduce,
 * disclose, distribute, modify, or otherwise prepare derivative works of this
 * Software or any portion thereof except pursuant to a signed license agreement
 * or nondisclosure agreement with Ambarella International LP or its authorized affiliates.
 * In the absence of such an agreement, you agree to promptly notify and return
 * this Software to Ambarella International LP.
 *
 * This file includes sample code and is only for internal testing and evaluation.  If you
 * distribute this sample code (whether in source, object, or binary code form), it will be
 * without any warranty or indemnity protection from Ambarella International LP or its affiliates.
 *
 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF NON-INFRINGEMENT,
 * MERCHANTABILITY, AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL AMBARELLA INTERNATIONAL LP OR ITS AFFILIATES BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; COMPUTER FAILURE OR MALFUNCTION; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 ******************************************************************************/

#include <stdio.h>
#include <cstring>
#include <sys/socket.h>
#include <asm-generic/socket.h>
#include <unistd.h>
#include <errno.h>

#include "eazyai_helper_socket.h"
#include "eazyai.h"

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

int eazyai_helper_tcp_init(eazyai_helper_socket_ctx_t *ctx, int port, const char *ip_addr)
{
	int rval = EA_SUCCESS;
	int opt = 1;

	do {
		if(ctx->serv_sock > 0) {
			eazyai_helper_tcp_deinit(ctx);
			ctx->serv_sock = -1;
		}

		ctx->serv_sock = socket(AF_INET , SOCK_STREAM , IPPROTO_TCP);
		if(ctx->serv_sock == -1) {
			EA_LOG_ERROR("socket create fail.\n");
			perror("sockfd create");
			rval = EA_FAIL;
			break;
		}

		//allow for port reuse
		if (setsockopt(ctx->serv_sock, SOL_SOCKET, SO_REUSEADDR, (const void *)&opt, sizeof(opt)) < 0) {
			EA_LOG_ERROR("socket set REUSEADDR fail.\n");
			perror("set REUSEADDR");
			rval = EA_FAIL;
			break;
		}

		memset(&(ctx->serv_addr) , 0 , sizeof(ctx->serv_addr));
		ctx->serv_addr.sin_family = AF_INET;
		ctx->serv_addr.sin_addr.s_addr = inet_addr(ip_addr);
		ctx->serv_addr.sin_port = htons(port);
		if(bind(ctx->serv_sock , (struct sockaddr*)& (ctx->serv_addr) , sizeof(ctx->serv_addr)) < 0) {
			EA_LOG_ERROR("socket bind fail.\n");
			perror("bind sockfd");
			rval = EA_FAIL;
			break;
		}

		if (listen(ctx->serv_sock, 1) < 0) {
			EA_LOG_ERROR("socket listen fail.\n");
			perror("listen socket");
			rval = EA_FAIL;
			break;
		}

		printf("Waiting to accept connection... \n");
		ctx->clnt_sock = accept(ctx->serv_sock, (struct sockaddr *)0, (socklen_t *)0);
		if (ctx->clnt_sock < 0) {
			EA_LOG_ERROR("socket accept fail.\n");
			perror("accept socket");
			rval = EA_FAIL;
			break;
		}
		printf("Socket is linked.\n");
	} while(0);
	if (rval != EA_SUCCESS) {
		eazyai_helper_tcp_deinit(ctx);
	}
	return rval;
}

void eazyai_helper_tcp_deinit(eazyai_helper_socket_ctx_t *ctx)
{
	if (ctx->serv_sock >0) {
		close(ctx->serv_sock);
		ctx->serv_sock = -1;
	}
	if (ctx->clnt_sock >0) {
		close(ctx->clnt_sock);
		ctx->clnt_sock = -1;
	}
	printf("Socket deinit.\n");
}

int eazyai_helper_tcp_receive(eazyai_helper_socket_ctx_t *ctx, int *recv_errno)
{
	ssize_t bytes_received;

	do {
		bytes_received = recv(ctx->clnt_sock, ctx->buf, EAZYAI_HELPER_SOCKET_BUFF_SIZE, 0);

		if (bytes_received > 0) {
			// Data received successfully
		} else if (bytes_received == 0) {
			// Connection closed by peer
			printf("Connection closed by peer.\n");
			break;
		} else {
			if (errno == EINTR) {
				*recv_errno = errno;
				printf("recv EINTR.\n");;
			} else {
				EA_LOG_ERROR("recv failed.\n");
				perror("recv failed");
			}
			break;
		}
	} while (0);

	return bytes_received;
}

int eazyai_helper_tcp_send(eazyai_helper_socket_ctx_t *ctx)
{
	int rval = EA_SUCCESS;

	do {
		EA_R_ASSERT(send(ctx->clnt_sock, ctx->buf, strlen(ctx->buf), MSG_DONTWAIT) > 0);
	} while (0);

	return rval;
}