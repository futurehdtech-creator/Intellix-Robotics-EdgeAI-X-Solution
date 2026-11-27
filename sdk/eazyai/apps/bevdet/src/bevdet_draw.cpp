/*!
 * @file bevdet_draw.cpp
 *
 * History:
 *  2024/01/19 - [Qiangqiang Zhang] created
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

#include <opencv2/opencv.hpp>

#include <Eigen/Core>
#include <Eigen/Dense>

#include "eazyai.h"
#include "eazyai_inf.h"
#include "vout_fb.h"
#include "bevdet_get_lua_cfg.h"
#include "bevdet_draw.h"


typedef struct draw_ctx_s {
	draw_params_t params;

	uint32_t fb_width;
	uint32_t fb_height;
	vout_fb_t *vout_fb;
	cv::Mat draw_img;

	bevdet_draw_info_t draw_info;
	pthread_mutex_t draw_result_lock;
	pthread_cond_t wakeup_read_draw_buf;
	scene_data_info_t *prepare_data_info;
} draw_ctx_t;


using namespace cv;
using namespace Eigen;
using namespace std;


#ifndef EA_BEVDET_MAX_STR_LEN
#define EA_BEVDET_MAX_STR_LEN		(128)
#endif
#define CAM_NAME_MARGIN			(20)
#define PI						(3.141592653)


static draw_ctx_t draw_ctx;
static float colors[6][3];

EA_LOG_DECLARE_LOCAL(EA_LOG_LEVEL_NOTICE);

static int depth2color(float depth, uint8_t &b, uint8_t &g, uint8_t &r)
{
	float gray = max(0.0, min((depth + 2.5) / 3.0, 1.0));
	if (gray == 1) {
		b = (uint8_t)(colors[5][0]);
		g = (uint8_t)(colors[5][1]);
		r = (uint8_t)(colors[5][2]);
		return 1;
	}

	float num_rank =  5;
	float rank = floor(gray * num_rank); // In which color system
	float diff = (gray - rank / num_rank) * num_rank; // Used to create a gradient effect
	int rank_int = (int) rank;

	b = (uint8_t)(colors[rank_int][0] + diff * (colors[rank_int + 1][0] - colors[rank_int][0]));
	g = (uint8_t)(colors[rank_int][1] + diff * (colors[rank_int + 1][1] - colors[rank_int][1]));
	r = (uint8_t)(colors[rank_int][2] + diff * (colors[rank_int + 1][2] - colors[rank_int][2]));

	return rank_int;
}

// Only Eigen can calculate here
static int get_uvs(bevdet_draw_info_t *draw_info, float* uvs, int j, int k)
{
	Eigen::Matrix<float,3,8> corner_38;
	ea_bevdet_box_t box = draw_info->final_results[j];

	// First draw 8 corners in frontego and then transfer the coordinates to cam coordinate system
	corner_38 << -box.x_size / 2, -box.x_size / 2, -box.x_size / 2 , -box.x_size / 2 ,box.x_size / 2 , box.x_size / 2 ,box.x_size / 2 ,box.x_size / 2 ,
				box.y_size / 2, -box.y_size / 2, box.y_size / 2, -box.y_size / 2, box.y_size / 2, -box.y_size / 2, box.y_size / 2, -box.y_size / 2,
				box.z_size + 1 , box.z_size + 1 , 0.0, 0.0, box.z_size + 1, box.z_size + 1, 0.0, 0.0;

	//get the rotz matrix
	float rot_sin = sinf(box.theta);
	float rot_cos = cosf(box.theta);
	Eigen::Matrix3f rotz_m;
	rotz_m << rot_cos, -rot_sin, (float)0.0,
			rot_sin, rot_cos, (float)0.0,
			(float)0.0, (float)0.0, (float)1.0;

	// convert
	Eigen::Vector3f box_center;
	box_center << box.x,
					box.y,
					box.z;

	// Get corners on global
	Eigen::Matrix<float,3,8> corner_38_r = rotz_m * corner_38;
	//  + x.y.z
	for (int i = 0; i < 8; i++) {
		corner_38_r(0,i) = corner_38_r(0,i) + box_center(0);
		corner_38_r(1,i) = corner_38_r(1,i) + box_center(1);
		corner_38_r(2,i) = corner_38_r(2,i) + box_center(2);
	}

	// And then switch the front ego to the camera coordinate system
	float *camera2ego_pin = draw_info->cam2ego_rots + k * 9; // front cam
	Eigen::Map<Eigen::Matrix3f> rot_eigen_(camera2ego_pin);
	Eigen::Matrix3f rot_eigen = rot_eigen_.transpose(); // Transpose
	Eigen::Matrix3f frontcam_ego2cam_r = rot_eigen.inverse(); // inverse

	float *cam2egotrans_pin = draw_info->cam2ego_trans + k * 3;
	Eigen::Map<Eigen::Vector3f> tran_eigen(cam2egotrans_pin);
	Eigen::Vector3f frontcam_ego2cam_tr = -frontcam_ego2cam_r * tran_eigen;


	Eigen::Matrix<float,3,8> corners_sensor = frontcam_ego2cam_r * corner_38_r;
	for (int i = 0; i < 8; i++) {
		corners_sensor(0,i) =  corners_sensor(0,i) + frontcam_ego2cam_tr(0);
		corners_sensor(1,i) =  corners_sensor(1,i) + frontcam_ego2cam_tr(1);
		corners_sensor(2,i) =  corners_sensor(2,i) + frontcam_ego2cam_tr(2);
	}

	//camera to image
	// Eigen::Map<Eigen::Matrix3f> intrin_eigen_(intrin);
	float *camera2image_pin = draw_info->camera2image + 9 * k;
	Eigen::Map<Eigen::Matrix3f> intrin_eigen_(camera2image_pin);
	Eigen::Matrix3f intrin_eigen = intrin_eigen_.transpose();
	Eigen::Matrix<float,3,8> corners_image = intrin_eigen * corners_sensor;
	//check if z < 0
	uint32_t show_img_h = draw_ctx.prepare_data_info->show_img_h;
	uint32_t show_img_w = draw_ctx.prepare_data_info->show_img_w;
	for (int i = 0; i < 8; i++) {
		corners_image(0,i) = corners_image(0,i) / corners_image(2,i);
		corners_image(1,i) = corners_image(1,i) / corners_image(2,i);

		uvs[i*3 + 0] = corners_image(0,i) * show_img_w / draw_ctx.params.src_width;
		uvs[i*3 + 1] = corners_image(1,i) * show_img_h / draw_ctx.params.src_height;
		uvs[i*3 + 2] = corners_image(2,i);
	}

	return 0;
}

int init_vout_drawer(int frame_buffer_id, draw_params_t *draw_params, scene_data_info_t *prepare_data_info)
{
	int rval = 0;
	vout_fb_properties_t *vout_fb_properties = NULL;

	do {
		memset((void *)&draw_ctx, 0, sizeof(draw_ctx_t));
		EA_LOG_SET_LOCAL(draw_params->log_level);

		// copy params
		memcpy(&draw_ctx.params, draw_params, sizeof(draw_params_t));

		// set up frame buffer
		draw_ctx.vout_fb = vout_fb_new(frame_buffer_id);
		EA_R_ASSERT(draw_ctx.vout_fb != NULL);

		vout_fb_properties = vout_fb_get_properties(draw_ctx.vout_fb);
		EA_R_ASSERT(vout_fb_properties != NULL);

		draw_ctx.fb_width = vout_fb_properties->resolution_width;
		draw_ctx.fb_height = vout_fb_properties->resolution_height;
		if (draw_ctx.fb_width != 1920 || draw_ctx.fb_height != 1080) {
			EA_LOG_ERROR("Please set frame_buffer to 1920x1080 !\n");
			rval = -1;
			break;
		}
		if (vout_fb_properties->bits_per_pixel != 16) {
			EA_LOG_ERROR("Please set frame_buffer mode to rgb565 !\n");
			rval = -1;
			break;
		}
		draw_ctx.draw_img = Mat(draw_ctx.fb_height, draw_ctx.fb_width, CV_8UC3, Scalar::all(0));

		// for depth2color
		float max_lumi = 200;
		colors[0][0] = max_lumi;
		colors[0][1] = 0;
		colors[0][2] = max_lumi;
		colors[1][0] = max_lumi;
		colors[1][1] = 0;
		colors[1][2] = 0;
		colors[2][0] = max_lumi;
		colors[2][1] = max_lumi;
		colors[2][2] = 0;
		colors[3][0] = 0;
		colors[3][1] = max_lumi;
		colors[3][2] = 0;
		colors[4][0] = 0;
		colors[4][1] = max_lumi;
		colors[4][2] = max_lumi;
		colors[5][0] = 0;
		colors[5][1] = 0;
		colors[5][2] = max_lumi;

		// for input files
		draw_ctx.prepare_data_info = prepare_data_info;
		uint32_t one_sample_show_img_data_size = prepare_data_info->one_sample_show_img_data_size;
		uint32_t one_sample_points_data_size = prepare_data_info->point_num;
		uint32_t one_sample_rots_data_size = prepare_data_info->rots_num;
		uint32_t one_sample_trans_data_size = prepare_data_info->trans_num;
		uint32_t one_sample_intrins_data_size = prepare_data_info->intrins_num;

		draw_ctx.draw_info.imgs_for_show = (uint8_t *)malloc(one_sample_show_img_data_size * sizeof(uint8_t));
		EA_R_ASSERT(draw_ctx.draw_info.imgs_for_show != NULL);
		draw_ctx.draw_info.point_cloud = (float *)malloc(one_sample_points_data_size * sizeof(float));
		EA_R_ASSERT(draw_ctx.draw_info.point_cloud != NULL);
		draw_ctx.draw_info.cam2ego_rots = (float *)malloc(one_sample_rots_data_size * sizeof(float));
		EA_R_ASSERT(draw_ctx.draw_info.cam2ego_rots != NULL);
		draw_ctx.draw_info.cam2ego_trans = (float *)malloc(one_sample_trans_data_size * sizeof(float));
		EA_R_ASSERT(draw_ctx.draw_info.cam2ego_trans != NULL);
		draw_ctx.draw_info.camera2image = (float *)malloc(one_sample_intrins_data_size * sizeof(float));
		EA_R_ASSERT(draw_ctx.draw_info.camera2image != NULL);

		EA_R_OK(pthread_mutex_init(&draw_ctx.draw_result_lock, NULL));
		EA_R_OK(pthread_cond_init(&draw_ctx.wakeup_read_draw_buf, NULL));
	} while (0);

	return rval;
}

void deinit_vout_drawer(void)
{
	pthread_mutex_destroy(&draw_ctx.draw_result_lock);
	pthread_cond_destroy(&draw_ctx.wakeup_read_draw_buf);

	if (draw_ctx.draw_info.imgs_for_show) {
		free(draw_ctx.draw_info.imgs_for_show);
		draw_ctx.draw_info.imgs_for_show = NULL;
	}
	if (draw_ctx.draw_info.point_cloud) {
		free(draw_ctx.draw_info.point_cloud);
		draw_ctx.draw_info.point_cloud = NULL;
	}
	if (draw_ctx.draw_info.cam2ego_rots) {
		free(draw_ctx.draw_info.cam2ego_rots);
		draw_ctx.draw_info.cam2ego_rots = NULL;
	}
	if (draw_ctx.draw_info.cam2ego_trans) {
		free(draw_ctx.draw_info.cam2ego_trans);
		draw_ctx.draw_info.cam2ego_trans = NULL;
	}
	if (draw_ctx.draw_info.camera2image) {
		free(draw_ctx.draw_info.camera2image);
		draw_ctx.draw_info.camera2image = NULL;
	}

	if (draw_ctx.vout_fb) {
		vout_fb_free(draw_ctx.vout_fb);
	}
}

bevdet_draw_info_t *get_bevdet_draw_info(void)
{
	return &draw_ctx.draw_info;
}

pthread_mutex_t *get_draw_result_lock(void)
{
	return &draw_ctx.draw_result_lock;
}

pthread_cond_t *get_read_draw_buf_cond(void)
{
	return &draw_ctx.wakeup_read_draw_buf;
}

static int draw_frame_buffer(bevdet_draw_info_t *draw_info)
{
	int rval = 0;
	vout_fb_area_buffer_t *vout_buffer = NULL;
	int fb_w = 0;
	int fb_h = 0;
	int fb_p = 0;
	uint8_t *fb_buf = NULL;
	char str_data[EA_BEVDET_MAX_STR_LEN];
	int camera_num = draw_ctx.params.camera_num;

	// prepare data info
	uint32_t show_img_w = draw_ctx.prepare_data_info->show_img_w;
	uint32_t show_img_h = draw_ctx.prepare_data_info->show_img_h;
	uint32_t one_sample_show_img_data_size = draw_ctx.prepare_data_info->one_sample_show_img_data_size;
	uint32_t one_sample_points_data_size = draw_ctx.prepare_data_info->point_num;

	do {
		vout_buffer = (vout_fb_area_buffer_t *)vout_fb_current_buffer(draw_ctx.vout_fb);
		EA_R_ASSERT(vout_buffer != NULL);

		fb_w = vout_buffer->width;
		fb_h = vout_buffer->height;
		fb_p = vout_buffer->pitch;
		fb_buf = vout_buffer->buf;

		// for framebuffer mode:rgb565, (High Byte) RGB (low byte)
		cv::Mat fb_buf_img(fb_h, fb_w, CV_8UC2, fb_buf, fb_p);

		// the draw_img is the same size as frame_buffer
		cv::Mat draw_img = draw_ctx.draw_img;  // Mat(fb_h, fb_w, CV_8UC3, Scalar::all(0));
		memset(draw_img.data, 0, fb_h * fb_w * 3); //1920x1080x3
		cv::Mat bevdet_img = draw_img(Rect(fb_w / 2, 0, fb_w / 2, fb_h));   // (960, 0, 960, 1080)

		// from loaded data
		float *points = draw_info->point_cloud;
		uint8_t *imgs_for_show = draw_info->imgs_for_show;

		// draw param
		float grid_size = 0.2;
		int Radius = 1;
		int Thickness = 1;
		int LineType = 8;
		int Shift = 0;
		float x_shift_to_center = bevdet_img.cols / 2;
		float y_shift_to_center = bevdet_img.rows / 2;
		int raw_img_migration = 5;

		// 1. Draw rectangle on bevdet_img
		for (int i =0; i < draw_info->bevdet_det_num; i++) { // EA_BEVDET_MAX_DETECT_NUM
			Eigen::Matrix<float,2,4> corner_24;
			corner_24 << -draw_info->final_results[i].x_size / 2, -draw_info->final_results[i].x_size / 2, draw_info->final_results[i].x_size / 2 , draw_info->final_results[i].x_size / 2 ,
			draw_info->final_results[i].y_size / 2, -draw_info->final_results[i].y_size / 2, draw_info->final_results[i].y_size / 2, -draw_info->final_results[i].y_size / 2;
			// p1,p2,p3,p4
			Eigen::Matrix2f rotz_m;
			// theta -> Quaternion -> ypr[0] -> + PI / 2
			float rot_sin = sinf(draw_info->final_results[i].theta + PI / 2);
			float rot_cos = cosf(draw_info->final_results[i].theta + PI / 2);
			rotz_m << rot_cos, -rot_sin, rot_sin, rot_cos;
			Eigen::Matrix<float,2,4> corner_r_24 = rotz_m * corner_24;

			// Rotate the center point 90 degrees as well
			Eigen::Matrix2f rotz_center;
			float center_sin = 1.0;
			float center_cos = 0.0;

			rotz_center << center_cos, -center_sin, center_sin, center_cos;
			Eigen::Matrix<float,2,1> center;
			center(0,0) = draw_info->final_results[i].x;
			center(1,0) = draw_info->final_results[i].y;
			Eigen::Matrix<float,2,1> center_r;
			center_r = rotz_center * center;

			for (int j = 0; j < 4; j++) {
				corner_r_24(0,j) =  corner_r_24(0,j) + center_r(0,0);
				corner_r_24(1,j) =  corner_r_24(1,j) + center_r(1,0);
			}

			float x_3 = corner_r_24(0,3) / grid_size + x_shift_to_center;
			float y_3 = -corner_r_24(1,3) / grid_size + y_shift_to_center;

			float x_2 = corner_r_24(0,2) / grid_size + x_shift_to_center;
			float y_2 = -corner_r_24(1,2) / grid_size + y_shift_to_center;

			float x_1 = corner_r_24(0,1) / grid_size + x_shift_to_center;
			float y_1 = -corner_r_24(1,1) / grid_size + y_shift_to_center;

			float x_0 = corner_r_24(0,0) / grid_size + x_shift_to_center;
			float y_0 = -corner_r_24(1,0) / grid_size + y_shift_to_center;

			// The x-direction of the car is the y-direction shown in the picture, so it needs to be reversed
			// Y needs to flip and rotate another 90 degrees
			Point2f point_0 = Point2f(x_0,y_0);
			Point2f point_1 = Point2f(x_1,y_1);
			Point2f point_2 = Point2f(x_2,y_2);
			Point2f point_3 = Point2f(x_3,y_3);

			// Draw rotated rectangle
			line(bevdet_img, point_0, point_1, Scalar(0,255,255), 2, LINE_8, 0);
			line(bevdet_img, point_1, point_3, Scalar(0,255,255), 2, LINE_8, 0);
			line(bevdet_img, point_3, point_2, Scalar(0,255,255), 2, LINE_8, 0);
			line(bevdet_img, point_2, point_0, Scalar(0,255,255), 2, LINE_8, 0);
		}
		//cv::imwrite("draw_rect_on_bev.jpg", draw_img);

		// 2. draw point cloud, x,y,z --> 3
		for (uint32_t i = 0; i < (one_sample_points_data_size / 3); i++) {
			float x = points[0 + 3*i];
			float y = points[1 + 3*i];
			float z = points[2 + 3*i];

			if (x < draw_ctx.params.bbox_coder_post_center_range_x_min || x > draw_ctx.params.bbox_coder_post_center_range_x_max \
				|| y < draw_ctx.params.bbox_coder_post_center_range_y_min || y > draw_ctx.params.bbox_coder_post_center_range_y_max \
				|| z < draw_ctx.params.bbox_coder_post_center_range_z_min || z > draw_ctx.params.bbox_coder_post_center_range_z_max) {
				continue;
			}

			// The x in metric should be x on the graph to the right
			float x_img = (x) / grid_size + x_shift_to_center;
			float y_img = - (y) / grid_size + y_shift_to_center; // Flip the y direction, refer to vis.py
			Point2f Center = Point2f(x_img, y_img);
			uint8_t r = 0, g = 0, b = 0;
			depth2color(z, b, g, r); // Calculate (bgr) based on depth for circle

			circle(bevdet_img, Center, Radius, Scalar(b, g, r), Thickness, LineType, Shift);
		}
		//cv::imwrite("draw_rect_cloud_on_bev.jpg", draw_img);

		// 3. draw 3D BBOX on original image
		Mat *raw_imgs[camera_num];

		int imgs_for_show_pitch = show_img_w * 3; // 480x3
		cv::Mat data_img_front_left(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show, imgs_for_show_pitch);
		cv::Mat data_img_front(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show + (one_sample_show_img_data_size / camera_num), imgs_for_show_pitch);
		cv::Mat data_img_front_right(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show + (one_sample_show_img_data_size / camera_num) * 2, imgs_for_show_pitch);
		cv::Mat data_img_back_left(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show + (one_sample_show_img_data_size / camera_num) * 3, imgs_for_show_pitch);
		cv::Mat data_img_back(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show + (one_sample_show_img_data_size / camera_num) * 4, imgs_for_show_pitch);
		cv::Mat data_img_back_right(show_img_h, show_img_w, CV_8UC3,
				imgs_for_show + (one_sample_show_img_data_size / camera_num) * 5, imgs_for_show_pitch);

		cv::Mat img_front_left =
			draw_img(Rect(0, 0, show_img_w, show_img_h));
		cv::Mat img_front =
			draw_img(Rect(0, show_img_h + raw_img_migration, show_img_w, show_img_h));
		cv::Mat img_front_right =
			draw_img(Rect(show_img_w + raw_img_migration, 0, show_img_w, show_img_h));
		cv::Mat img_back_left =
			draw_img(Rect(0, 2 * (show_img_h + raw_img_migration), show_img_w, show_img_h));
		cv::Mat img_back =
			draw_img(Rect(show_img_w + raw_img_migration, show_img_h + raw_img_migration, show_img_w, show_img_h));
		cv::Mat img_back_right =
			draw_img(Rect(show_img_w + raw_img_migration, 2 * (show_img_h + raw_img_migration), show_img_w, show_img_h));

		// copy original image to draw image
		data_img_front_left.copyTo(img_front_left);
		data_img_front.copyTo(img_front);
		data_img_front_right.copyTo(img_front_right);
		data_img_back_left.copyTo(img_back_left);
		data_img_back.copyTo(img_back);
		data_img_back_right.copyTo(img_back_right);

		// come from draw_image
		raw_imgs[0] = &img_front_left;
		raw_imgs[1] = &img_front;
		raw_imgs[2] = &img_front_right;
		raw_imgs[3] = &img_back_left;
		raw_imgs[4] = &img_back;
		raw_imgs[5] = &img_back_right;

		// get the eight points, draw 3d-bbox on original image
		float uvs[24];   // 3 * 8
		for (int i = 0; i < camera_num; i++) {
			Mat image = *raw_imgs[i];

			for (int j = 0; j < draw_info->bevdet_det_num; j++) { // EA_BEVDET_MAX_DETECT_NUM
				//get the uv
				memset(uvs, 0, 3*8*sizeof(float));
				get_uvs(draw_info, uvs, j, i);

				if((uvs[3*0+2]<0) || (uvs[3*1+2]<0) ||
					(uvs[3*2+2]<0) ||(uvs[3*3+2]<0) ||
					(uvs[3*4+2]<0) ||(uvs[3*5+2]<0) ||
					(uvs[3*6+2]<0) ||(uvs[3*7+2]<0)) {
					continue;
				}

				//draw 3d bbox
				line(image, Point(uvs[3 * 0 + 0], uvs[3 * 0 + 1]), Point(uvs[3 * 1 + 0], uvs[3 * 1 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 0 + 0], uvs[3 * 0 + 1]), Point(uvs[3 * 2 + 0], uvs[3 * 2 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 0 + 0], uvs[3 * 0 + 1]), Point(uvs[3 * 4 + 0], uvs[3 * 4 + 1]),Scalar(0,255,255),1);

				line(image, Point(uvs[3 * 1 + 0], uvs[3 * 1 + 1]), Point(uvs[3 * 3 + 0], uvs[3 * 3 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 1 + 0], uvs[3 * 1 + 1]), Point(uvs[3 * 5 + 0], uvs[3 * 5 + 1]),Scalar(0,255,255),1);

				line(image, Point(uvs[3 * 2 + 0], uvs[3 * 2 + 1]), Point(uvs[3 * 3 + 0], uvs[3 * 3 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 2 + 0], uvs[3 * 2 + 1]), Point(uvs[3 * 6 + 0], uvs[3 * 6 + 1]),Scalar(0,255,255),1);

				line(image, Point(uvs[3 * 3 + 0], uvs[3 * 3 + 1]), Point(uvs[3 * 7 + 0], uvs[3 * 7 + 1]),Scalar(0,255,255),1);

				line(image, Point(uvs[3 * 4 + 0], uvs[3 * 4 + 1]), Point(uvs[3 * 5 + 0], uvs[3 * 5 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 4 + 0], uvs[3 * 4 + 1]), Point(uvs[3 * 6 + 0], uvs[3 * 6 + 1]),Scalar(0,255,255),1);

				line(image, Point(uvs[3 * 5 + 0], uvs[3 * 5 + 1]), Point(uvs[3 * 7 + 0], uvs[3 * 7 + 1]),Scalar(0,255,255),1);
				line(image, Point(uvs[3 * 6 + 0], uvs[3 * 6 + 1]), Point(uvs[3 * 7 + 0], uvs[3 * 7 + 1]),Scalar(0,255,255),1);
			}
		}
		//cv::imwrite("draw_rect_cloud_on_bev-3d.jpg", draw_img);

		// 4. draw text on original image
		putText(draw_img, "FRONT LEFT", Point(CAM_NAME_MARGIN, CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		putText(draw_img, "FRONT RIGHT", Point(show_img_w + raw_img_migration + CAM_NAME_MARGIN, CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		putText(draw_img, "FRONT", Point(CAM_NAME_MARGIN, show_img_h + raw_img_migration + CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		putText(draw_img, "BACK",
			Point(show_img_w + raw_img_migration + CAM_NAME_MARGIN, show_img_h + raw_img_migration + CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		putText(draw_img, "BACK LEFT",
			Point(CAM_NAME_MARGIN, 2 * (show_img_h + raw_img_migration) + CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		putText(draw_img, "BACK RIGHT",
			Point(show_img_w + raw_img_migration + CAM_NAME_MARGIN, 2 * (show_img_h + raw_img_migration) + CAM_NAME_MARGIN),
			FONT_HERSHEY_COMPLEX_SMALL, 1, Scalar(0,0,255), 2, 8, false);
		//cv::imwrite("draw_rect_cloud_on_bev-3d-text.jpg", draw_img);

		// 5. draw debug info
		sprintf(str_data, "Inference time: %.2f ms, Postprocess time: %.2f ms",
			draw_info->inf_time / (float)1000, draw_info->postproc_time / (float)1000);
		putText(draw_img, str_data, Point(30, 3 * (show_img_h + raw_img_migration) + 50),
			FONT_HERSHEY_COMPLEX, 1, Scalar(200, 200, 0), 2, 8, false);

		// cvt for amba_fb
		cvtColor(draw_img, fb_buf_img, COLOR_BGR2BGR565);

		EA_R_OK(vout_fb_refresh(draw_ctx.vout_fb));
	} while (0);

	return rval;
}


extern volatile int bevdet_run_flag;
void *draw_result_func(void *arg)
{
	int rval = 0;
	bevdet_draw_info_t *draw_info = &draw_ctx.draw_info;
	unsigned long start_time = 0;

	while (bevdet_run_flag) {
		pthread_mutex_lock(&draw_ctx.draw_result_lock);
		while (draw_info->write_draw_buf_flag) {
			pthread_cond_wait(&draw_ctx.wakeup_read_draw_buf, &draw_ctx.draw_result_lock);
		}

		start_time = ea_gettime_us();
		EA_R_OK(draw_frame_buffer(draw_info));
		EA_LOG_DEBUG("Draw result time: %lu us\n", ea_gettime_us() - start_time);

		draw_info->write_draw_buf_flag = 1;
		pthread_mutex_unlock(&draw_ctx.draw_result_lock);
	}

	return (void *)(unsigned long)rval;
}


