/*******************************************************************************
 * bevdet_inf_arm.c
 *
 * History:
 *  2024/01/09  - [Changheng Sun] created
 *  2024/02/09  - [Qiangqiang Zhang] modified
 *
 *
 * Copyright (c) 2024 Ambarella International LP
 *
 * This file and its contents ( "Software" ) are protected by intellectual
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


#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "ea_bevdet_inf.h"
#include "bevdet_inf_arm.h"


typedef struct {
	float x;
	float y;
} Point_t;

typedef struct boxes_pred_s {
	uint32_t candidate_bbox_num;
	uint32_t *candidate_bbox_idx;
	ea_bevdet_box_t *candidate_bboxes;
} boxes_pred;

#ifndef EA_BEVDET_MAX_STR_LEN
#define EA_BEVDET_MAX_STR_LEN			(128)
#endif
#define SINGLE_NMS_NUM				(500)

static const float EPS = 1e-8;


static void set(Point_t *pt, float _x, float _y)
{
	pt->x = _x;
	pt->y = _y;
}

static float cross_two_points(const Point_t *a, const Point_t *b)
{
	return a->x * b->y - a->y * b->x;
}

static float cross_three_points(const Point_t *p1, const Point_t *p2, const Point_t *p0)
{
	return (p1->x - p0->x) * (p2->y - p0->y) - (p2->x - p0->x) * (p1->y - p0->y);
}

static int check_rect_cross(const Point_t *p1, const Point_t *p2,
	const Point_t *q1, const Point_t *q2)
{
	int ret = fmin(p1->x, p2->x) <= fmax(q1->x, q2->x) &&
		fmin(q1->x, q2->x) <= fmax(p1->x, p2->x) &&
		fmin(p1->y, p2->y) <= fmax(q1->y, q2->y) &&
		fmin(q1->y, q2->y) <= fmax(p1->y, p2->y);

	return ret;
}

static int intersection(const Point_t *p1, const Point_t *p0,	const Point_t *q1, const Point_t *q0, 	Point_t *ans)
{
	// fast exclusion
	if (check_rect_cross(p0, p1, q0, q1) == 0) return 0;

	// check cross standing
	float s1 = cross_three_points(q0, p1, p0);
	float s2 = cross_three_points(p1, q1, p0);
	float s3 = cross_three_points(p0, q1, q0);
	float s4 = cross_three_points(q1, p1, q0);

	if (!(s1 * s2 > 0 && s3 * s4 > 0)) return 0;

	// calculate intersection of two lines
	float s5 = cross_three_points(q1, p1, p0);
	if (fabs(s5 - s1) > EPS) {
		ans->x = (s5 * q0->x - s1 * q1->x) / (s5 - s1);
		ans->y = (s5 * q0->y - s1 * q1->y) / (s5 - s1);
	} else {
		float a0 = p0->y - p1->y, b0 = p1->x - p0->x, c0 = p0->x * p1->y - p1->x * p0->y;
		float a1 = q0->y - q1->y, b1 = q1->x - q0->x, c1 = q0->x * q1->y - q1->x * q0->y;
		float D = a0 * b1 - a1 * b0;

		ans->x = (b0 * c1 - b1 * c0) / D;
		ans->y = (a1 * c0 - a0 * c1) / D;
	}

	return 1;
}

static int check_in_box2d(ea_bevdet_box_t* box, const Point_t *p, float scale_factor)
{
	// params: box (5) [x1, y1, x2, y2, angle]
	const float MARGIN = 1e-5;

	float center_x = box->x;
	float center_y = box->y;
	float angle_cos = cos(-box->theta),
		angle_sin =
		sin(-box->theta);  // rotate the Point_t in the opposite direction of box
	float rot_x =
		(p->x - center_x) * angle_cos + (p->y - center_y) * angle_sin + center_x;
	float rot_y =
		-(p->x - center_x) * angle_sin + (p->y - center_y) * angle_cos + center_y;

	// printf("box: (%.3f, %.3f, %.3f, %.3f, %.3f)\n", box->x, box->y, box->theta, box->x_size, box->y_size);
	// printf("center: (%.3f, %.3f), cossin(%.3f, %.3f), src(%.3f, %.3f), rot(%.3f, %.3f)\n",
	//	center_x, center_y, angle_cos, angle_sin, p->x, p->y, rot_x, rot_y);

	float x1 = box->x - box->x_size * scale_factor / 2;
	float y1 = box->y - box->y_size * scale_factor / 2;
	float x2 = box->x + box->x_size * scale_factor / 2;
	float y2 = box->y + box->y_size * scale_factor / 2;

	return (rot_x > x1 - MARGIN && rot_x < x2 + MARGIN &&
		rot_y > y1 - MARGIN && rot_y < y2 + MARGIN);
}

static void rotate_around_center(const Point_t *center,
	const float angle_cos,
	const float angle_sin, Point_t *p)
{
	float new_x =
		(p->x - center->x) * angle_cos + (p->y - center->y) * angle_sin + center->x;
	float new_y =
		-(p->x - center->x) * angle_sin + (p->y - center->y) * angle_cos + center->y;
	// p.set(new_x, new_y);
	set(p,new_x, new_y);
}

static int point_cmp(const Point_t *a, const Point_t *b, const Point_t *center)
{
	return atan2(a->y - center->y, a->x - center->x) >
		atan2(b->y - center->y, b->x - center->x);
}

static float box_overlap(ea_bevdet_box_t* box_a, ea_bevdet_box_t* box_b, float* nms_rescale_factor_)
{
	//rescale : x_size, y_size, z_size xywh -> xyxy

	int a_cls = (int)(box_a->cls);
	int b_cls = (int)(box_b->cls);
	// float a_rescale_factor = nms_rescale_factor_[box_a->cls];
	float a_rescale_factor = nms_rescale_factor_[a_cls];
	float a_xsize = box_a->x_size * a_rescale_factor;
	float a_ysize = box_a->y_size * a_rescale_factor;
	float a_x1 = box_a->x - a_xsize / 2;
	float a_x2 = box_a->x + a_xsize / 2;
	float a_y1 = box_a->y - a_ysize / 2;
	float a_y2 = box_a->y + a_ysize / 2;

	// float b_rescale_factor = nms_rescale_factor_[box_b->cls];
	float b_rescale_factor = nms_rescale_factor_[b_cls];

	float b_xsize = box_b->x_size * b_rescale_factor;
	float b_ysize = box_b->y_size * b_rescale_factor;
	float b_x1 = box_b->x - b_xsize / 2;
	float b_x2 = box_b->x + b_xsize / 2;
	float b_y1 = box_b->y - b_ysize / 2;
	float b_y2 = box_b->y + b_ysize / 2;

	Point_t center_a;
	Point_t center_b;
	set(&center_a, box_a->x, box_a->y);
	set(&center_b, box_b->x, box_b->y);

	// 3———————2
	// |       |
	// |       |
	// 0———————1
	Point_t box_a_corners[5];
	set(&box_a_corners[0], a_x1, a_y1); // left bottom
	set(&box_a_corners[1], a_x2, a_y1); // right bottom
	set(&box_a_corners[2], a_x2, a_y2); // right top
	set(&box_a_corners[3], a_x1, a_y2); // left top

	Point_t box_b_corners[5];
	set(&box_b_corners[0], b_x1, b_y1);
	set(&box_b_corners[1], b_x2, b_y1);
	set(&box_b_corners[2], b_x2, b_y2);
	set(&box_b_corners[3], b_x1, b_y2);

	float a_angle_cos = cos(box_a->theta), a_angle_sin = sin(box_a->theta);
	float b_angle_cos = cos(box_b->theta), b_angle_sin = sin(box_b->theta);

	for (int k = 0; k < 4; k++) {
		rotate_around_center(&center_a, a_angle_cos, a_angle_sin, &box_a_corners[k]);
		rotate_around_center(&center_b, b_angle_cos, b_angle_sin, &box_b_corners[k]);
	}

	box_a_corners[4] = box_a_corners[0];
	box_b_corners[4] = box_b_corners[0];

	// get intersection of lines
	Point_t cross_points[16];
	Point_t poly_center;
	int cnt = 0, flag = 0;
	// poly_center.set(0, 0); zyhan c++ -> c

	set(&poly_center, 0,0);

	// The intersection of lines
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			flag = intersection(&box_a_corners[i + 1], &box_a_corners[i],
				&box_b_corners[j + 1], &box_b_corners[j],
				&cross_points[cnt]);
			if (flag) {
				// poly_center = poly_center + cross_points[cnt];
				poly_center.x = poly_center.x + cross_points[cnt].x;
				poly_center.y = poly_center.y + cross_points[cnt].y;
				cnt++;
			}
		}
	}

	// check corners
	for (int k = 0; k < 4; k++) {
		if (check_in_box2d(box_a, &box_b_corners[k], a_rescale_factor)) {
			// poly_center = poly_center + box_b_corners[k];
			poly_center.x = poly_center.x + box_b_corners[k].x;
			poly_center.y = poly_center.y + box_b_corners[k].y;
			cross_points[cnt] = box_b_corners[k];
			cnt++;
		}
		if (check_in_box2d(box_b, &box_a_corners[k], b_rescale_factor)) {
			// poly_center = poly_center + box_a_corners[k];
			poly_center.x = poly_center.x + box_a_corners[k].x;
			poly_center.y = poly_center.y + box_a_corners[k].y;
			cross_points[cnt] = box_a_corners[k];
			cnt++;
		}
	}

	poly_center.x /= cnt;
	poly_center.y /= cnt;

	// sort the points of polygon, Clockwise arrangement
	Point_t temp;
	for (int j = 0; j < cnt - 1; j++) {
		for (int i = 0; i < cnt - j - 1; i++) {
			if (point_cmp(&cross_points[i], &cross_points[i + 1], &poly_center)) {
				temp = cross_points[i];
				cross_points[i] = cross_points[i + 1];
				cross_points[i + 1] = temp;
			}
		}
	}

	// get the overlap areas
	float area = 0;
	for (int k = 0; k < cnt - 1; k++) {
		Point_t point1;
		point1.x = cross_points[k].x - cross_points[0].x;
		point1.y = cross_points[k].y - cross_points[0].y;

		Point_t point2;
		point2.x = cross_points[k+1].x - cross_points[0].x;
		point2.y = cross_points[k+1].y - cross_points[0].y;
		area += cross_two_points(&point1, &point2);
	}

	float s_overlap = fabs(area) / 2.0;

	return s_overlap;
}

static float iou_bev(ea_bevdet_box_t* box_a, ea_bevdet_box_t* box_b, float* nms_rescale_factor_)
{
	int a_cls = (int)(box_a->cls);
	int b_cls = (int)(box_b->cls);

	// float sa = box_a->x_size * nms_rescale_factor_[box_a->cls] * box_a->y_size * nms_rescale_factor_[box_a->cls];
	// float sb = box_b->x_size * nms_rescale_factor_[box_b->cls] * box_b->y_size * nms_rescale_factor_[box_b->cls];
	float sa = box_a->x_size * nms_rescale_factor_[a_cls] * box_a->y_size * nms_rescale_factor_[a_cls];
	float sb = box_b->x_size * nms_rescale_factor_[b_cls] * box_b->y_size * nms_rescale_factor_[b_cls];
	float s_overlap = box_overlap(box_a, box_b, nms_rescale_factor_);

	return s_overlap / fmaxf(sa + sb -s_overlap, EPS);
}

static int scale_nms(ea_bevdet_box_t pred_boxes[], uint32_t pred_boxes_size,float* nms_rescale_factor_, float nms_threshold)
{
	uint32_t box_idx1 = 0;
	uint32_t box_idx2 = 0;

	for (box_idx1 = 0; box_idx1 < pred_boxes_size; box_idx1++) {
		if (pred_boxes[box_idx1].del_mask == 1) {
			continue;
		}

		for (box_idx2 = box_idx1 + 1; box_idx2 < pred_boxes_size; box_idx2++) {
			if (pred_boxes[box_idx2].del_mask == 1) {
				continue;
			}

			float iou = iou_bev(&pred_boxes[box_idx1], &pred_boxes[box_idx2], nms_rescale_factor_);

			if (iou > nms_threshold) {
				pred_boxes[box_idx2].del_mask = 1;
			}
		}
	}

	return 0;
}

static int circle_nms(ea_bevdet_box_t pred_boxes[], uint32_t pred_boxes_size, float min_radius)
{
	uint32_t box_idx1 = 0;
	uint32_t box_idx2 = 0;

	for (box_idx1 = 0; box_idx1 < pred_boxes_size; box_idx1++) {
		if (pred_boxes[box_idx1].del_mask == 1.0) {
			continue;
		}

		for (box_idx2 = box_idx1 + 1; box_idx2 < pred_boxes_size; box_idx2++) {
			if (pred_boxes[box_idx2].del_mask == 1.0) {
				continue;
			}
			//calculate center distance between i and j box
			float dist = pow((pred_boxes[box_idx1].x - pred_boxes[box_idx2].x),2) + pow((pred_boxes[box_idx1].y - pred_boxes[box_idx2].y),2);
			if (dist <= min_radius) {
				pred_boxes[box_idx2].del_mask = 1.0;
			}
		}
	}

	return 0;
}

static void swap_val(uint32_t *a, uint32_t *b)
{
	uint32_t temp = *b;
	*b = *a;
	*a = temp;
}

// make_heap
static void max_heapify(uint32_t *idx_ptr, ea_bevdet_box_t *total_candidate_bboxs, int start, int end)
{
	int dad = start;
	int son = dad * 2 + 1;

	// printf("dad:%d, son:%d\n",dad, son);
	while (son <= end) {
		if (son + 1 <= end && total_candidate_bboxs[idx_ptr[son]].score < total_candidate_bboxs[idx_ptr[son + 1]].score) {
			son++;
		}

		if (total_candidate_bboxs[idx_ptr[dad]].score > total_candidate_bboxs[idx_ptr[son]].score) {
			return;
		} else {
			swap_val(&idx_ptr[dad], &idx_ptr[son]);
			dad = son;
			son = dad * 2 + 1;
		}
	}
}

static void top_k_with_score(boxes_pred *candidate_bboxs_info, int k)
{
	uint32_t *bbox_idx = candidate_bboxs_info->candidate_bbox_idx; // 0 ~ 16384
	ea_bevdet_box_t *total_candidate_bboxs = candidate_bboxs_info->candidate_bboxes;
	int it = 0, len = candidate_bboxs_info->candidate_bbox_num;

	if (len < 1) {
		return;
	}

	// Starting from the middle, end is the last one
	for (it = len / 2 - 1; it >= 0; it--) {
		max_heapify(bbox_idx, total_candidate_bboxs, it, len - 1);
	}
	int it_end = (len - k - 1) > 0 ? (len - k - 1) : 0;
	for (it = len - 1; it > it_end; it--) {
		swap_val(&bbox_idx[0], &bbox_idx[it]);
		max_heapify(bbox_idx, total_candidate_bboxs, 0, it - 1);
	}
}

static int split_string(char dst[][EA_BEVDET_MAX_STR_LEN], int max_unm, char* str, const char* spl)
{
	int n = 0;
	char *result = NULL;

	result = strtok(str, spl);
	while (result != NULL) {
		snprintf(dst[n], EA_BEVDET_MAX_STR_LEN, "%s", result);
		n++;
		result = strtok(NULL, spl);

		if (n == max_unm) {
			break;
		}
	}

	return n;
}

int bevdet_inf_arm_init(ea_bevdet_t *bevdet_inf_ctx, ea_bevdet_params_t *bevdet_inf_params)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(EA_LOG_LEVEL_NOTICE);
	int num = 0, task_id = 0, j = 0;
	ea_bevdet_cfg_t *bevdet_cfg = NULL;
	int task_num = 0;

	do {
		EA_R_ASSERT(bevdet_inf_ctx != NULL);
		EA_LOG_SET_LOCAL(bevdet_inf_ctx->log_level);

		bevdet_cfg = &bevdet_inf_params->bevdet_cfg;
		task_num = bevdet_cfg->pts_bbox_head_task_num;

		bevdet_inf_ctx->arm.score_threshold = bevdet_inf_params->score_threshold;
		bevdet_inf_ctx->arm.pts_bbox_head_task_num = bevdet_cfg->pts_bbox_head_task_num;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_x_min = bevdet_cfg->bbox_coder_post_center_range_x_min;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_y_min = bevdet_cfg->bbox_coder_post_center_range_y_min;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_z_min = bevdet_cfg->bbox_coder_post_center_range_z_min;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_x_max = bevdet_cfg->bbox_coder_post_center_range_x_max;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_y_max = bevdet_cfg->bbox_coder_post_center_range_y_max;
		bevdet_inf_ctx->arm.bbox_coder_post_center_range_z_max = bevdet_cfg->bbox_coder_post_center_range_z_max;

		bevdet_inf_ctx->arm.bboxes_topk = (ea_bevdet_box_t *)malloc(SINGLE_NMS_NUM * sizeof(ea_bevdet_box_t));
		EA_R_ASSERT(bevdet_inf_ctx->arm.bboxes_topk != NULL);
		memset(bevdet_inf_ctx->arm.bboxes_topk, 0, SINGLE_NMS_NUM * sizeof(ea_bevdet_box_t));

		bevdet_inf_ctx->arm.nms_type = \
				(char (*)[EA_BEVDET_MAX_STR_LEN])malloc(sizeof(char) * task_num * EA_BEVDET_MAX_STR_LEN);
		EA_R_ASSERT(bevdet_inf_ctx->arm.nms_type != NULL);
		memset(bevdet_inf_ctx->arm.nms_type, 0, sizeof(char) * task_num * EA_BEVDET_MAX_STR_LEN);
		num = split_string(bevdet_inf_ctx->arm.nms_type, task_num, bevdet_cfg->pts_nms_type, ",");
		EA_R_ASSERT(num == task_num);

		bevdet_inf_ctx->arm.min_radius = (float *)malloc(sizeof(float) * task_num);
		EA_R_ASSERT(bevdet_inf_ctx->arm.min_radius != NULL);
		memset(bevdet_inf_ctx->arm.min_radius, 0, sizeof(float) * task_num);
		memcpy(bevdet_inf_ctx->arm.min_radius, bevdet_cfg->pts_min_radius, sizeof(float) * task_num);

		bevdet_inf_ctx->arm.nms_thr = (float *)malloc(sizeof(float) * task_num);
		EA_R_ASSERT(bevdet_inf_ctx->arm.nms_thr != NULL);
		memset(bevdet_inf_ctx->arm.nms_thr, 0, sizeof(float) * task_num);
		memcpy(bevdet_inf_ctx->arm.nms_thr, bevdet_cfg->pts_nms_thr, sizeof(float) * task_num);

		bevdet_inf_ctx->arm.cls_offset = (int *)malloc(sizeof(int) * task_num);
		EA_R_ASSERT(bevdet_inf_ctx->arm.cls_offset != NULL);
		memset(bevdet_inf_ctx->arm.cls_offset, 0, sizeof(int) * task_num);
		for (task_id = 0; task_id < task_num; task_id++) {
			for (j = 0; j < task_id; j++) {
				bevdet_inf_ctx->arm.cls_offset[task_id] += bevdet_cfg->pts_bbox_head_task_class_num[j];
			}
		}

		bevdet_inf_ctx->arm.nms_rescale_factor = (float (*)[2])malloc(sizeof(float) * task_num * 2);
		EA_R_ASSERT(bevdet_inf_ctx->arm.nms_rescale_factor != NULL);
		memset(bevdet_inf_ctx->arm.nms_rescale_factor, 0, sizeof(float) * task_num * 2);
		memcpy(bevdet_inf_ctx->arm.nms_rescale_factor, bevdet_cfg->pts_nms_rescale_factor, sizeof(float) * task_num * 2);

		for (int i = 0; i < task_num; i++) {
			EA_LOG_DEBUG("nms_type:%s, min_radius:%f, nms_thr:%f, cls_offset:%d, nms_rescale_factor:[%f, %f]\n",
				bevdet_inf_ctx->arm.nms_type[i], bevdet_inf_ctx->arm.min_radius[i],
				bevdet_inf_ctx->arm.nms_thr[i], bevdet_inf_ctx->arm.cls_offset[i],
				bevdet_inf_ctx->arm.nms_rescale_factor[i][0], bevdet_inf_ctx->arm.nms_rescale_factor[i][1]);
		}
	} while(0);

	if (rval < 0) {
		if (bevdet_inf_ctx->arm.nms_rescale_factor) {
			free(bevdet_inf_ctx->arm.nms_rescale_factor);
			bevdet_inf_ctx->arm.nms_rescale_factor = NULL;
		}
		if (bevdet_inf_ctx->arm.cls_offset) {
			free(bevdet_inf_ctx->arm.cls_offset);
			bevdet_inf_ctx->arm.cls_offset = NULL;
		}
		if (bevdet_inf_ctx->arm.nms_thr) {
			free(bevdet_inf_ctx->arm.nms_thr);
			bevdet_inf_ctx->arm.nms_thr = NULL;
		}
		if (bevdet_inf_ctx->arm.min_radius) {
			free(bevdet_inf_ctx->arm.min_radius);
			bevdet_inf_ctx->arm.min_radius = NULL;
		}
		if (bevdet_inf_ctx->arm.nms_type) {
			free(bevdet_inf_ctx->arm.nms_type);
			bevdet_inf_ctx->arm.nms_type = NULL;
		}
		if (bevdet_inf_ctx->arm.bboxes_topk) {
			free(bevdet_inf_ctx->arm.bboxes_topk);
			bevdet_inf_ctx->arm.bboxes_topk = NULL;
		}
	}

	return rval;
}

void bevdet_inf_arm_deinit(ea_bevdet_t *bevdet_inf_ctx)
{
	if (bevdet_inf_ctx->arm.nms_rescale_factor) {
		free(bevdet_inf_ctx->arm.nms_rescale_factor);
		bevdet_inf_ctx->arm.nms_rescale_factor = NULL;
	}
	if (bevdet_inf_ctx->arm.cls_offset) {
		free(bevdet_inf_ctx->arm.cls_offset);
		bevdet_inf_ctx->arm.cls_offset = NULL;
	}
	if (bevdet_inf_ctx->arm.nms_thr) {
		free(bevdet_inf_ctx->arm.nms_thr);
		bevdet_inf_ctx->arm.nms_thr = NULL;
	}
	if (bevdet_inf_ctx->arm.min_radius) {
		free(bevdet_inf_ctx->arm.min_radius);
		bevdet_inf_ctx->arm.min_radius = NULL;
	}
	if (bevdet_inf_ctx->arm.nms_type) {
		free(bevdet_inf_ctx->arm.nms_type);
		bevdet_inf_ctx->arm.nms_type = NULL;
	}
	if (bevdet_inf_ctx->arm.bboxes_topk) {
		free(bevdet_inf_ctx->arm.bboxes_topk);
		bevdet_inf_ctx->arm.bboxes_topk = NULL;
	}
}

// get data from BEVDET_head and perform post-processing
int bevdet_inf_arm_run(ea_bevdet_t *bevdet_inf_ctx, bevdet_inf_cvflow_result_t *bevdet_cvflow_result,
	ea_bevdet_result_t *bevdet_inf_result)
{
	int rval = EA_SUCCESS;
	EA_LOG_DEFINE_LOCAL_IN_FUNC(bevdet_inf_ctx->log_level);

	ea_bevdet_box_t *pred_box = bevdet_inf_result->pred_box;
	float score_threshold = bevdet_inf_ctx->arm.score_threshold;
	int task_num = bevdet_inf_ctx->arm.pts_bbox_head_task_num;

	__fp16 *xs_port_virt_addr = NULL;
	__fp16 *ys_port_virt_addr = NULL;
	__fp16 *hei_port_virt_addr = NULL;
	__fp16 *dim_port_virt_addr = NULL;
	__fp16 *rot_port_virt_addr = NULL;
	__fp16 *score_port_virt_addr = NULL;
	uint8_t *cls_port_virt_addr = NULL;

	const ea_data_format_t *xs_data_format = NULL;
	const ea_data_format_t *ys_data_format = NULL;
	const ea_data_format_t *hei_data_format = NULL;
	const ea_data_format_t *dim_data_format = NULL;
	const ea_data_format_t *rot_data_format = NULL;
	const ea_data_format_t *score_data_format = NULL;
	const ea_data_format_t *cls_data_format = NULL;

	int total_num = 0, task_id = 0;
	int i = 0, k = 0, index = 0, new_index = 0;
	int h = 0, w = 0, output_w = 0, output_h = 0, candidates_max_num = 0;
	int xs_out_w = 0, xs_out_h = 0, ys_out_w = 0, ys_out_h = 0, hei_out_w = 0, hei_out_h = 0, dim_out_w = 0, dim_out_h = 0;
	int rot_out_w = 0, rot_out_h = 0, score_out_w = 0, score_out_h = 0, cls_out_w = 0, cls_out_h = 0;
	float x = 0.0f, y = 0.0f, hei = 0.0f;
	int xs_port_id = 0, ys_port_id = 0, hei_port_id = 0, dim_port_id = 0;
	int rot_port_id = 0, score_port_id = 0, cls_port_id = 0;
	uint32_t pred_box_cnt = 0;

	int malloc_flag = 0;
	boxes_pred boxes_container;
	memset(&boxes_container, 0, sizeof(boxes_pred));

	// k = fmin(pred_box_cnt, SINGLE_NMS_NUM);
	ea_bevdet_box_t *bboxes_topk = bevdet_inf_ctx->arm.bboxes_topk;

	// 6 task
	for (task_id = 0; task_id < task_num; task_id++) {
		xs_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 0;  // dim: (1, 1, 128, 128), data_fmt: (1, 0, 1, 0)
		ys_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 1;   // dim: (1, 1, 128, 128), data_fmt: (1, 0, 1, 0)
		hei_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 2;  // dim: (1, 1, 128, 128), data_fmt: (1, 0, 4, 0)
		dim_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 3;  // dim: (1, 3, 128, 128),  data_fmt: (0, 1, xx, 0)
		rot_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 4;  // dim: (1, 2, 128, 128), data_fmt: (1, 0, 6, 0)
		// vel_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 5; // dim: (1, 2, 128, 128), data_fmt: (1, 1, xx, 0)
		score_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 6;  // dim: (1, 1, 128, 128), data_fmt: (0, 0, 8, 0)
		cls_port_id = task_id * EA_BEVDET_OUTPUT_NUM_PER_TASK + 7;    // dim: (1, 1, 128, 128), data_fmt: (0, 0, 0, 0)

		xs_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[xs_port_id]));
		ys_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[ys_port_id]));
		hei_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[hei_port_id]));
		dim_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[dim_port_id]));
		rot_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[rot_port_id]));
		score_port_virt_addr = (__fp16 *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[score_port_id]));
		cls_port_virt_addr = (uint8_t *)(ea_tensor_data(bevdet_cvflow_result->output_tensor[cls_port_id]));

		xs_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[xs_port_id])[EA_W];
		xs_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[xs_port_id])[EA_H];
		ys_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[ys_port_id])[EA_W];
		ys_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[ys_port_id])[EA_H];
		hei_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[hei_port_id])[EA_W];
		hei_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[hei_port_id])[EA_H];
		dim_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[dim_port_id])[EA_W];
		dim_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[dim_port_id])[EA_H];
		rot_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[rot_port_id])[EA_W];
		rot_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[rot_port_id])[EA_H];
		score_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[score_port_id])[EA_W];
		score_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[score_port_id])[EA_H];
		cls_out_w = ea_tensor_shape(bevdet_cvflow_result->output_tensor[cls_port_id])[EA_W];
		cls_out_h = ea_tensor_shape(bevdet_cvflow_result->output_tensor[cls_port_id])[EA_H];
		EA_R_ASSERT(xs_out_w == ys_out_w && ys_out_w == hei_out_w && hei_out_w == dim_out_w \
			&& dim_out_w == rot_out_w && rot_out_w == score_out_w && score_out_w == cls_out_w);
		EA_R_ASSERT(xs_out_h == ys_out_h && ys_out_h == hei_out_h && hei_out_h == dim_out_h \
			&& dim_out_h == rot_out_h && rot_out_h == score_out_h && score_out_h == cls_out_h);
		output_w = xs_out_w;
		output_h = xs_out_h;
		candidates_max_num = output_w * output_h;

		// get data format. sign,datasize,exp_offset,exp_bits
		xs_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[xs_port_id]);
		ys_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[ys_port_id]);
		hei_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[hei_port_id]);
		dim_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[dim_port_id]);
		rot_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[rot_port_id]);
		score_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[score_port_id]);
		cls_data_format = ea_tensor_data_format(bevdet_cvflow_result->output_tensor[cls_port_id]);
		EA_R_ASSERT(xs_data_format->sign == 1 && xs_data_format->datasize == 1 && xs_data_format->exp_offset == 0 && xs_data_format->exp_bits == 4);
		EA_R_ASSERT(ys_data_format->sign == 1 && ys_data_format->datasize == 1 && ys_data_format->exp_offset == 0 && ys_data_format->exp_bits == 4);
		EA_R_ASSERT(hei_data_format->sign == 1 && hei_data_format->datasize == 1 && hei_data_format->exp_offset == 0 && hei_data_format->exp_bits == 4);
		EA_R_ASSERT(dim_data_format->sign == 1 && dim_data_format->datasize == 1 && dim_data_format->exp_offset == 0 && dim_data_format->exp_bits == 4);
		EA_R_ASSERT(rot_data_format->sign == 1 && rot_data_format->datasize == 1 && rot_data_format->exp_offset == 0 && rot_data_format->exp_bits == 4);
		EA_R_ASSERT(score_data_format->sign == 1 && score_data_format->datasize == 1 && score_data_format->exp_offset == 0 && score_data_format->exp_bits == 4);
		EA_R_ASSERT(cls_data_format->sign == 0 && cls_data_format->datasize == 0 && cls_data_format->exp_offset == 0 && cls_data_format->exp_bits == 0);

		// malloc
		if (malloc_flag == 0) {
			boxes_container.candidate_bbox_idx = (uint32_t *)malloc(sizeof(uint32_t) * candidates_max_num);
			EA_R_ASSERT(boxes_container.candidate_bbox_idx != NULL);
			boxes_container.candidate_bboxes = (ea_bevdet_box_t *)malloc(sizeof(ea_bevdet_box_t) * candidates_max_num);
			EA_R_ASSERT(boxes_container.candidate_bboxes != NULL);
			malloc_flag = 1;
		}
		boxes_container.candidate_bbox_num = 0;
		memset(boxes_container.candidate_bbox_idx, 0, sizeof(uint32_t) * candidates_max_num);
		memset(boxes_container.candidate_bboxes, 0, sizeof(ea_bevdet_box_t) * candidates_max_num);


		// Translated the network output into a box and placed it in this container
		// 16384 box, 128x128
		for(i = 0; i < candidates_max_num; i++) {
			boxes_container.candidate_bbox_idx[i] = i;
		}

		pred_box_cnt = 0;  //qqzhang
		for (h = 0; h < output_h; h++) {
			for (w = 0; w < output_w; w++) {
				index = w + output_w * h;

				// printf("score check %d:\n", *(pnet->out_pair[score_port_id].virt_addr + index) );
				if (*(score_port_virt_addr + index) < score_threshold) {
					//low_score ++;
					continue;
				}

				x = *(xs_port_virt_addr + index);
				y = *(ys_port_virt_addr + index);
				hei = *(hei_port_virt_addr + index);

				if (x < bevdet_inf_ctx->arm.bbox_coder_post_center_range_x_min \
					|| x > bevdet_inf_ctx->arm.bbox_coder_post_center_range_x_max \
					|| y < bevdet_inf_ctx->arm.bbox_coder_post_center_range_y_min \
					|| y > bevdet_inf_ctx->arm.bbox_coder_post_center_range_y_max \
					|| hei < bevdet_inf_ctx->arm.bbox_coder_post_center_range_z_min \
					|| hei > bevdet_inf_ctx->arm.bbox_coder_post_center_range_z_max) {
					continue;
				}

				//ea_bevdet_box_t box;
				boxes_container.candidate_bboxes[pred_box_cnt].x = x;
				boxes_container.candidate_bboxes[pred_box_cnt].y = y;
				boxes_container.candidate_bboxes[pred_box_cnt].z = hei;     // This is not used
				boxes_container.candidate_bboxes[pred_box_cnt].x_size = *(dim_port_virt_addr + index);
				boxes_container.candidate_bboxes[pred_box_cnt].y_size = *(dim_port_virt_addr + index + output_w * output_h);
				boxes_container.candidate_bboxes[pred_box_cnt].z_size = *(dim_port_virt_addr + index + output_w * output_h * 2); // This is not used
				// boxes_container.candidate_bboxes[pred_box_cnt].z = hei - box.z_size*0.5; // Can be reduced during the show result
				// rots is: sin, cos
				boxes_container.candidate_bboxes[pred_box_cnt].theta = atan2(*(rot_port_virt_addr + index),
					*(rot_port_virt_addr + index + output_w * output_h));
				// box.vel_x = out_data->vels[rot_index];   // This is not used
				// box.vel_y = out_data->vels[rot_index + output_h * output_w];   // This is not used
				boxes_container.candidate_bboxes[pred_box_cnt].score = *(score_port_virt_addr + index);
				boxes_container.candidate_bboxes[pred_box_cnt].cls = *(cls_port_virt_addr + index);
				boxes_container.candidate_bboxes[pred_box_cnt].del_mask = 0.0;

				pred_box_cnt ++;
			}
		}
		//printf("task %d, pred_box_cnt:%d\n", task_id, pred_box_cnt);
		if (pred_box_cnt == 0) {
			// printf("NO BOX FOR TASK %d\n",task_id);
			continue;
		}

		// topK
		boxes_container.candidate_bbox_num = pred_box_cnt;  // Predicted reasonable number of boxes
		k = fmin(pred_box_cnt, SINGLE_NMS_NUM); // The output of reasonable boxes may not have 500

		// printf("-----k: %d------\n", k);
		top_k_with_score(&boxes_container, k);

		/*get the topk bboxes*/
		memset(bboxes_topk, 0, SINGLE_NMS_NUM * sizeof(ea_bevdet_box_t));

		// Convert Min-heap to Max-heap
		for(index = 0; index < k; index++) {
			new_index = boxes_container.candidate_bbox_idx[pred_box_cnt - 1 - index];
			bboxes_topk[index] = boxes_container.candidate_bboxes[new_index];
		}

		/*apply nms*/
		if (strcmp(bevdet_inf_ctx->arm.nms_type[task_id], "circle")==0) {
			circle_nms(bboxes_topk, k, bevdet_inf_ctx->arm.min_radius[task_id]);
		}
		if (strcmp(bevdet_inf_ctx->arm.nms_type[task_id], "rotate")==0) {
			scale_nms(bboxes_topk, k, bevdet_inf_ctx->arm.nms_rescale_factor[task_id], bevdet_inf_ctx->arm.nms_thr[task_id]);
		}

		// printf("get the NMS final result:\n");
		for (i = 0; i < k; i++) {
			if (!bboxes_topk[i].del_mask && (bboxes_topk[i].score >= score_threshold)) {
				if(total_num == EA_BEVDET_MAX_DETECT_NUM) {
					EA_LOG_NOTICE("[Warning]!!! Truncate the number of detections to MAX_NUM:[%d] \n", EA_BEVDET_MAX_DETECT_NUM);
					break;
				}

				bboxes_topk[i].cls = bboxes_topk[i].cls + bevdet_inf_ctx->arm.cls_offset[task_id];
				bboxes_topk[i].z = bboxes_topk[i].z - bboxes_topk[i].z_size * 0.5;
				pred_box[total_num] = bboxes_topk[i];

				total_num ++;
			}
		}
	}
	bevdet_inf_result->det_num = total_num;

	if (boxes_container.candidate_bbox_idx) {
		free(boxes_container.candidate_bbox_idx);
		boxes_container.candidate_bbox_idx = NULL;
	}
	if (boxes_container.candidate_bboxes) {
		free(boxes_container.candidate_bboxes);
		boxes_container.candidate_bboxes = NULL;
	}

	return rval;
}


