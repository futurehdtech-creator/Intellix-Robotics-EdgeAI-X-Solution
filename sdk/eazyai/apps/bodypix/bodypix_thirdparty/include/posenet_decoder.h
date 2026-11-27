/*******************************************************************************
*** Code URL ***
https://github.com/google-coral/edgetpu
This code was composed by Dmitriy Kovalev, Qiqi Xiao, weiranzhao.

*** Code License ***
							Apache License
					  Version 2.0, January 2004
				   http://www.apache.org/licenses/

TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION

1. Definitions.

 "License" shall mean the terms and conditions for use, reproduction,
 and distribution as defined by Sections 1 through 9 of this document.

 "Licensor" shall mean the copyright owner or entity authorized by
 the copyright owner that is granting the License.

 "Legal Entity" shall mean the union of the acting entity and all
 other entities that control, are controlled by, or are under common
 control with that entity. For the purposes of this definition,
 "control" means (i) the power, direct or indirect, to cause the
 direction or management of such entity, whether by contract or
 otherwise, or (ii) ownership of fifty percent (50%) or more of the
 outstanding shares, or (iii) beneficial ownership of such entity.

 "You" (or "Your") shall mean an individual or Legal Entity
 exercising permissions granted by this License.

 "Source" form shall mean the preferred form for making modifications,
 including but not limited to software source code, documentation
 source, and configuration files.

 "Object" form shall mean any form resulting from mechanical
 transformation or translation of a Source form, including but
 not limited to compiled object code, generated documentation,
 and conversions to other media types.

 "Work" shall mean the work of authorship, whether in Source or
 Object form, made available under the License, as indicated by a
 copyright notice that is included in or attached to the work
 (an example is provided in the Appendix below).

 "Derivative Works" shall mean any work, whether in Source or Object
 form, that is based on (or derived from) the Work and for which the
 editorial revisions, annotations, elaborations, or other modifications
 represent, as a whole, an original work of authorship. For the purposes
 of this License, Derivative Works shall not include works that remain
 separable from, or merely link (or bind by name) to the interfaces of,
 the Work and Derivative Works thereof.

 "Contribution" shall mean any work of authorship, including
 the original version of the Work and any modifications or additions
 to that Work or Derivative Works thereof, that is intentionally
 submitted to Licensor for inclusion in the Work by the copyright owner
 or by an individual or Legal Entity authorized to submit on behalf of
 the copyright owner. For the purposes of this definition, "submitted"
 means any form of electronic, verbal, or written communication sent
 to the Licensor or its representatives, including but not limited to
 communication on electronic mailing lists, source code control systems,
 and issue tracking systems that are managed by, or on behalf of, the
 Licensor for the purpose of discussing and improving the Work, but
 excluding communication that is conspicuously marked or otherwise
 designated in writing by the copyright owner as "Not a Contribution."

 "Contributor" shall mean Licensor and any individual or Legal Entity
 on behalf of whom a Contribution has been received by Licensor and
 subsequently incorporated within the Work.

2. Grant of Copyright License. Subject to the terms and conditions of
 this License, each Contributor hereby grants to You a perpetual,
 worldwide, non-exclusive, no-charge, royalty-free, irrevocable
 copyright license to reproduce, prepare Derivative Works of,
 publicly display, publicly perform, sublicense, and distribute the
 Work and such Derivative Works in Source or Object form.

3. Grant of Patent License. Subject to the terms and conditions of
 this License, each Contributor hereby grants to You a perpetual,
 worldwide, non-exclusive, no-charge, royalty-free, irrevocable
 (except as stated in this section) patent license to make, have made,
 use, offer to sell, sell, import, and otherwise transfer the Work,
 where such license applies only to those patent claims licensable
 by such Contributor that are necessarily infringed by their
 Contribution(s) alone or by combination of their Contribution(s)
 with the Work to which such Contribution(s) was submitted. If You
 institute patent litigation against any entity (including a
 cross-claim or counterclaim in a lawsuit) alleging that the Work
 or a Contribution incorporated within the Work constitutes direct
 or contributory patent infringement, then any patent licenses
 granted to You under this License for that Work shall terminate
 as of the date such litigation is filed.

4. Redistribution. You may reproduce and distribute copies of the
 Work or Derivative Works thereof in any medium, with or without
 modifications, and in Source or Object form, provided that You
 meet the following conditions:

 (a) You must give any other recipients of the Work or
	 Derivative Works a copy of this License; and

 (b) You must cause any modified files to carry prominent notices
	 stating that You changed the files; and

 (c) You must retain, in the Source form of any Derivative Works
	 that You distribute, all copyright, patent, trademark, and
	 attribution notices from the Source form of the Work,
	 excluding those notices that do not pertain to any part of
	 the Derivative Works; and

 (d) If the Work includes a "NOTICE" text file as part of its
	 distribution, then any Derivative Works that You distribute must
	 include a readable copy of the attribution notices contained
	 within such NOTICE file, excluding those notices that do not
	 pertain to any part of the Derivative Works, in at least one
	 of the following places: within a NOTICE text file distributed
	 as part of the Derivative Works; within the Source form or
	 documentation, if provided along with the Derivative Works; or,
	 within a display generated by the Derivative Works, if and
	 wherever such third-party notices normally appear. The contents
	 of the NOTICE file are for informational purposes only and
	 do not modify the License. You may add Your own attribution
	 notices within Derivative Works that You distribute, alongside
	 or as an addendum to the NOTICE text from the Work, provided
	 that such additional attribution notices cannot be construed
	 as modifying the License.

 You may add Your own copyright statement to Your modifications and
 may provide additional or different license terms and conditions
 for use, reproduction, or distribution of Your modifications, or
 for any such Derivative Works as a whole, provided Your use,
 reproduction, and distribution of the Work otherwise complies with
 the conditions stated in this License.

5. Submission of Contributions. Unless You explicitly state otherwise,
 any Contribution intentionally submitted for inclusion in the Work
 by You to the Licensor shall be under the terms and conditions of
 this License, without any additional terms or conditions.
 Notwithstanding the above, nothing herein shall supersede or modify
 the terms of any separate license agreement you may have executed
 with Licensor regarding such Contributions.

6. Trademarks. This License does not grant permission to use the trade
 names, trademarks, service marks, or product names of the Licensor,
 except as required for reasonable and customary use in describing the
 origin of the Work and reproducing the content of the NOTICE file.

7. Disclaimer of Warranty. Unless required by applicable law or
 agreed to in writing, Licensor provides the Work (and each
 Contributor provides its Contributions) on an "AS IS" BASIS,
 WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
 implied, including, without limitation, any warranties or conditions
 of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or FITNESS FOR A
 PARTICULAR PURPOSE. You are solely responsible for determining the
 appropriateness of using or redistributing the Work and assume any
 risks associated with Your exercise of permissions under this License.

8. Limitation of Liability. In no event and under no legal theory,
 whether in tort (including negligence), contract, or otherwise,
 unless required by applicable law (such as deliberate and grossly
 negligent acts) or agreed to in writing, shall any Contributor be
 liable to You for damages, including any direct, indirect, special,
 incidental, or consequential damages of any character arising as a
 result of this License or out of the use or inability to use the
 Work (including but not limited to damages for loss of goodwill,
 work stoppage, computer failure or malfunction, or any and all
 other commercial damages or losses), even if such Contributor
 has been advised of the possibility of such damages.

9. Accepting Warranty or Additional Liability. While redistributing
 the Work or Derivative Works thereof, You may choose to offer,
 and charge a fee for, acceptance of support, warranty, indemnity,
 or other liability obligations and/or rights consistent with this
 License. However, in accepting such obligations, You may act only
 on Your own behalf and on Your sole responsibility, not on behalf
 of any other Contributor, and only if You agree to indemnify,
 defend, and hold each Contributor harmless for any liability
 incurred by, or claims asserted against, such Contributor by reason
 of your accepting any such warranty or additional liability.

END OF TERMS AND CONDITIONS

APPENDIX: How to apply the Apache License to your work.

 To apply the Apache License to your work, attach the following
 boilerplate notice, with the fields enclosed by brackets "[]"
 replaced with your own identifying information. (Don't include
 the brackets!)  The text should be enclosed in the appropriate
 comment syntax for the file format. We also recommend that a
 file or class name and description of purpose be included on the
 same "printed page" as the copyright notice for easier
 identification within third-party archives.

Copyright [yyyy] [name of copyright owner]

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

  http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
******************************************************************************/
#ifndef EDGETPU_CPP_POSENET_POSENET_DECODER_H_
#define EDGETPU_CPP_POSENET_POSENET_DECODER_H_

#include <ostream>
#include <queue>
#include <vector>

namespace coral {

// An adjacency list representing the directed edges connecting keypoints.
struct AdjacencyList {
  AdjacencyList() = default;
  AdjacencyList(const AdjacencyList&) = default;
  AdjacencyList& operator=(const AdjacencyList&) = default;

  explicit AdjacencyList(const int n_nodes)
      : child_ids(n_nodes), edge_ids(n_nodes) {}

  // child_ids[i] is a vector holding the node ids of all children of the i-th
  // node and edge_ids[i] is a vector holding the edge ids of all edges stemming
  // from the i-th node. If the k-th edge in the graph starts at the i-th node
  // and ends at the j-th node, then child_ids[i] and edge_ids will contain j
  // and k, respectively, at corresponding positions.
  std::vector<std::vector<int>> child_ids;
  std::vector<std::vector<int>> edge_ids;
};

namespace posenet_decoder_op {

static constexpr int kNumKeypoints = 17;

// These 16 edges allow traversing of the pose graph along the mid_offsets (see
// paper for details).
static constexpr int kNumEdges = 16;

struct Point {
  float y;  // all coordinate pairs always use y first.
  float x;
};

struct PoseKeypoints {
  Point keypoint[posenet_decoder_op::kNumKeypoints];
};

struct PoseKeypointScores {
  float keypoint[posenet_decoder_op::kNumKeypoints];
};

// Decodes poses from the score map, the short and mid offsets.
// "Block space" refers to the output y and z size of the network.
// For example if the network that takes a (353,481) (y,x) input image will have
// an output field of 23, 31. Thus the sizes of the input vectors to this
// functions will be
//   scores: 23x31xkNumKeypoints
//   short_offsets 23x31x2*kNumKeypoints (x and y per keypoint)
//   mid_offsets 23x31x2*2*kNumEdges (x and y for each fwd and bwd edge)
// Thus height and width need to be set to 23 and 31 respectively.
// nms_radius must also be given in these units.
// The output coordinates will be in pixel coordinates.
//
// For details see https://arxiv.org/abs/1803.08225
// PersonLab: Person Pose Estimation and Instance Segmentation with a
// Bottom-Up, Part-Based, Geometric Embedding Model
// George Papandreou, Tyler Zhu, Liang-Chieh Chen, Spyros Gidaris,
// Jonathan Tompson, Kevin Murphy

int DecodeAllPoses(
    const float* scores,                    // As logits, not post sigmoid
    const float* short_offsets,             // in block space (not pixels)
    const float* mid_offsets,               // in block space (not pixels)
    int height,                             // in block space (not pixels)
    int width,                              // in block space (not pixels)
    int max_detections,                     // maximum number of poses to detect
    float score_threshold,                  // between 0 and 1
    int mid_short_offset_refinement_steps,  // roughly 1-10
    float nms_radius,  // exclusion radius for keypoint of the same kind
                       // between different poses
    int stride,        // Stride of network - used to rescale keypoints
                       // into pixelspace. Typically stride=16
    PoseKeypoints* pose_keypoints,  // pointer to preallocated buffer of size
                                    // [max_detections*sizeof(PoseKeypoints)]
    PoseKeypointScores*
        pose_keypoint_scores,  // pointer to preallocated buffer
                               // of size
                               // [max_detections*sizeof(PoseKeypointScores)]
    float* pose_scores         // pointer to preallocated buffer of size
                               // [max_detections*sizeof(float)]
);

}  // namespace posenet_decoder_op

// Defines a 2-D keypoint with (x, y) float coordinates and its type id.
struct KeypointWithScore {
  KeypointWithScore(const posenet_decoder_op::Point& _point, const int _id,
                    const float _score)
      : point(_point), id(_id), score(_score) {}
  posenet_decoder_op::Point point;
  int id;
  float score;
  // NOLINTNEXTLINE: clang-diagnostic-unused-function
  friend std::ostream& operator<<(std::ostream& ost,
                                  const KeypointWithScore& keypoint) {
    return ost << keypoint.point.y << ", " << keypoint.point.x << ", "
               << keypoint.id << ", " << keypoint.score;
  }
};

// Defines a comparator which allows us to rank keypoints based on their score.
struct KeypointWithScoreComparator {
  bool operator()(const KeypointWithScore& lhs,
                  const KeypointWithScore& rhs) const {
    return lhs.score < rhs.score;
  }
};

using DecreasingScoreKeypointPriorityQueue =
    std::priority_queue<KeypointWithScore, std::vector<KeypointWithScore>,
                        KeypointWithScoreComparator>;

void DecreasingArgSort(const float* scores, const size_t len,
                       std::vector<int>* indices);

void DecreasingArgSort(const std::vector<float>& scores,
                       std::vector<int>* indices);

float ComputeSquaredDistance(const posenet_decoder_op::Point& a,
                             const posenet_decoder_op::Point& b);

float Sigmoid(const float x);

float Logodds(const float x);

void BuildLinearInterpolation(const float x, const int n, int* x_floor,
                              int* x_ceil, float* x_lerp);

void BuildBilinearInterpolation(const float y, const float x, const int height,
                                const int width, const int num_channels,
                                int* top_left, int* top_right, int* bottom_left,
                                int* bottom_right, float* y_lerp,
                                float* x_lerp);

void SampleTensorAtMultipleChannels(const float* tensor, const int height,
                                    const int width, const int num_channels,
                                    const float y, const float x,
                                    const int* result_channels,
                                    const size_t n_result_channels,
                                    float* result);

float SampleTensorAtSingleChannel(const float* tensor, const int height,
                                  const int width, const int num_channels,
                                  const posenet_decoder_op::Point& point,
                                  const int c);

posenet_decoder_op::Point FindDisplacedPosition(
    const float* short_offsets, const float* mid_offsets, const int height,
    const int width, const int num_keypoints, const int num_edges,
    const posenet_decoder_op::Point& source, const int edge_id,
    const int target_id, const int mid_short_offset_refinement_steps);

AdjacencyList BuildAdjacencyList();

void BacktrackDecodePose(
    const float* scores, const float* short_offsets, const float* mid_offsets,
    const int height, const int width, const int num_keypoints,
    const int num_edges, const KeypointWithScore& root,
    const AdjacencyList& adjacency_list,
    const int mid_short_offset_refinement_steps,
    posenet_decoder_op::PoseKeypoints* pose_keypoints,
    posenet_decoder_op::PoseKeypointScores* keypoint_scores);

void BuildKeypointWithScoreQueue(const float* scores,
                                 const float* short_offsets, const int height,
                                 const int width, const int num_keypoints,
                                 const float score_threshold,
                                 const int local_maximum_radius,
                                 DecreasingScoreKeypointPriorityQueue* queue);

bool PassKeypointNMS(const posenet_decoder_op::PoseKeypoints* poses,
                     const size_t n_poses, const KeypointWithScore& keypoint,
                     const float squared_nms_radius);

void FindOverlappingKeypoints(const posenet_decoder_op::PoseKeypoints& pose1,
                              const posenet_decoder_op::PoseKeypoints& pose2,
                              const float squared_radius,
                              std::vector<bool>* mask);

void PerformSoftKeypointNMS(
    const std::vector<int>& decreasing_indices,
    const posenet_decoder_op::PoseKeypoints* all_keypoint_coords,
    const posenet_decoder_op::PoseKeypointScores* all_keypoint_scores,
    const int num_keypoints, const float squared_nms_radius, const int topk,
    std::vector<float>* all_instance_scores);

}  // namespace coral

#endif  // EDGETPU_CPP_POSENET_POSENET_DECODER_H_
