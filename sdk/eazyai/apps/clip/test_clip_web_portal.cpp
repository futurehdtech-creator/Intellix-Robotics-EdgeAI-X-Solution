#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

constexpr size_t kMaxRequestBody = 1024 * 1024;
constexpr int kListenBacklog = 16;

struct HttpRequest {
	std::string method;
	std::string target;
	std::string path;
	std::string query;
	std::map<std::string, std::string> headers;
	std::string body;
};

struct HttpResponse {
	int status = 200;
	std::string content_type = "text/plain; charset=utf-8";
	std::string body;
	std::map<std::string, std::string> headers;
};

enum class JobStatus {
	Queued,
	Running,
	Stopping,
	Succeeded,
	Failed,
	Stopped,
};

struct Job {
	std::string id;
	std::string app_id;
	std::string title;
	std::string status_message;
	std::string created_at;
	std::string started_at;
	std::string finished_at;
	std::string command_display;
	std::vector<std::string> command;
	std::string working_dir;
	std::string job_dir;
	std::string stdout_path;
	std::string stderr_path;
	std::string result_json_path;
	std::string txt_result_path;
	std::string output_dir;
	std::string query_text;
	std::string image_path;
	std::string reference_image_path;
	std::string image_list_path;
	std::string prompt_list_path;
	std::string run_mode;
	std::string draw_mode;
	std::string stream_id;
	std::string canvas_id;
	std::vector<std::string> gallery_files;
	std::vector<std::string> auto_stopped_job_ids;
	JobStatus status = JobStatus::Queued;
	int exit_code = -1;
	pid_t pid = -1;
	pid_t process_group_id = -1;
	bool stop_requested = false;
	int stop_signal = 0;
};

struct ServerContext {
	std::string bind_host = "0.0.0.0";
	int port = 8080;
	std::string clip_dir;
	std::string clipseg_dir;
	std::string web_root;
	std::string job_root;
	std::string config_path;
	std::mutex jobs_mutex;
	std::mutex config_mutex;
	std::map<std::string, std::map<std::string, std::string>> saved_config;
	std::map<std::string, std::shared_ptr<Job>> jobs_by_id;
	std::vector<std::string> job_order;
	std::atomic<int> job_counter{0};
	std::atomic<bool> stop{false};
	int server_fd = -1;
};

ServerContext *g_server_ctx = nullptr;

bool stop_job_process(const std::shared_ptr<Job> &job, bool force, std::string &message);

std::string trim(const std::string &value)
{
	size_t start = 0;
	size_t end = value.size();

	while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) {
		++start;
	}
	while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
		--end;
	}
	return value.substr(start, end - start);
}

std::string to_lower(std::string value)
{
	std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
		return static_cast<char>(std::tolower(ch));
	});
	return value;
}

std::string json_escape(const std::string &value)
{
	std::ostringstream oss;
	for (unsigned char ch : value) {
		switch (ch) {
		case '\\':
			oss << "\\\\";
			break;
		case '"':
			oss << "\\\"";
			break;
		case '\n':
			oss << "\\n";
			break;
		case '\r':
			oss << "\\r";
			break;
		case '\t':
			oss << "\\t";
			break;
		default:
			if (ch < 0x20) {
				oss << "\\u"
				    << std::hex << std::setw(4) << std::setfill('0')
				    << static_cast<int>(ch)
				    << std::dec << std::setfill(' ');
			} else {
				oss << static_cast<char>(ch);
			}
			break;
		}
	}
	return oss.str();
}

std::string shell_escape(const std::string &value)
{
	std::string result = "'";
	for (char ch : value) {
		if (ch == '\'') {
			result += "'\\''";
		} else {
			result += ch;
		}
	}
	result += "'";
	return result;
}

std::string url_decode(const std::string &value)
{
	std::string result;
	result.reserve(value.size());
	for (size_t i = 0; i < value.size(); ++i) {
		if (value[i] == '+') {
			result.push_back(' ');
		} else if (value[i] == '%' && i + 2 < value.size()) {
			char buf[3] = {value[i + 1], value[i + 2], '\0'};
			char *end = nullptr;
			long v = std::strtol(buf, &end, 16);
			if (end != nullptr && *end == '\0') {
				result.push_back(static_cast<char>(v));
				i += 2;
			} else {
				result.push_back(value[i]);
			}
		} else {
			result.push_back(value[i]);
		}
	}
	return result;
}

std::string url_encode(const std::string &value)
{
	std::ostringstream oss;
	for (unsigned char ch : value) {
		if ((ch >= 'a' && ch <= 'z') ||
			(ch >= 'A' && ch <= 'Z') ||
			(ch >= '0' && ch <= '9') ||
			ch == '-' || ch == '_' || ch == '.' || ch == '~' || ch == '/' ) {
			oss << static_cast<char>(ch);
		} else if (ch == ' ') {
			oss << '+';
		} else {
			oss << '%' << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
			    << static_cast<int>(ch)
			    << std::nouppercase << std::dec << std::setfill(' ');
		}
	}
	return oss.str();
}

std::map<std::string, std::string> parse_urlencoded(const std::string &body)
{
	std::map<std::string, std::string> data;
	size_t start = 0;
	while (start <= body.size()) {
		size_t end = body.find('&', start);
		if (end == std::string::npos) {
			end = body.size();
		}
		std::string part = body.substr(start, end - start);
		size_t eq = part.find('=');
		std::string key = url_decode(eq == std::string::npos ? part : part.substr(0, eq));
		std::string value = url_decode(eq == std::string::npos ? "" : part.substr(eq + 1));
		if (!key.empty()) {
			data[key] = value;
		}
		if (end == body.size()) {
			break;
		}
		start = end + 1;
	}
	return data;
}

std::string now_local_string()
{
	auto now = std::chrono::system_clock::now();
	std::time_t t = std::chrono::system_clock::to_time_t(now);
	struct tm tm_info {};
	localtime_r(&t, &tm_info);
	std::ostringstream oss;
	oss << std::put_time(&tm_info, "%Y-%m-%d %H:%M:%S");
	return oss.str();
}

std::string timestamp_for_id()
{
	auto now = std::chrono::system_clock::now();
	std::time_t t = std::chrono::system_clock::to_time_t(now);
	struct tm tm_info {};
	localtime_r(&t, &tm_info);
	std::ostringstream oss;
	oss << std::put_time(&tm_info, "%Y%m%d_%H%M%S");
	return oss.str();
}

std::string status_to_string(JobStatus status)
{
	switch (status) {
	case JobStatus::Queued:
		return "queued";
	case JobStatus::Running:
		return "running";
	case JobStatus::Stopping:
		return "stopping";
	case JobStatus::Succeeded:
		return "succeeded";
	case JobStatus::Failed:
		return "failed";
	case JobStatus::Stopped:
	default:
		return "stopped";
	}
}

bool is_terminal_status(JobStatus status)
{
	return status == JobStatus::Succeeded || status == JobStatus::Failed || status == JobStatus::Stopped;
}

bool can_stop_status(JobStatus status)
{
	return status == JobStatus::Queued || status == JobStatus::Running || status == JobStatus::Stopping;
}

bool ensure_directory(const std::string &path)
{
	std::error_code ec;
	if (path.empty()) {
		return false;
	}
	if (fs::exists(path, ec)) {
		return fs::is_directory(path, ec);
	}
	return fs::create_directories(path, ec);
}

bool file_exists(const std::string &path)
{
	std::error_code ec;
	return !path.empty() && fs::exists(path, ec) && fs::is_regular_file(path, ec);
}

bool dir_exists(const std::string &path)
{
	std::error_code ec;
	return !path.empty() && fs::exists(path, ec) && fs::is_directory(path, ec);
}

std::string read_file(const std::string &path, bool binary = false)
{
	std::ifstream ifs(path, binary ? (std::ios::binary | std::ios::in) : std::ios::in);
	if (!ifs) {
		return "";
	}
	std::ostringstream oss;
	oss << ifs.rdbuf();
	return oss.str();
}

bool write_text_file(const std::string &path, const std::string &content)
{
	std::ofstream ofs(path, std::ios::out | std::ios::trunc);
	if (!ofs) {
		return false;
	}
	ofs << content;
	return static_cast<bool>(ofs);
}

bool load_saved_config(ServerContext &ctx)
{
	std::ifstream ifs(ctx.config_path);
	if (!ifs) {
		return true;
	}

	std::map<std::string, std::map<std::string, std::string>> loaded;
	std::string line;
	while (std::getline(ifs, line)) {
		line = trim(line);
		if (line.empty() || line[0] == '#') {
			continue;
		}
		size_t equal_pos = line.find('=');
		size_t dot_pos = line.find('.');
		if (equal_pos == std::string::npos || dot_pos == std::string::npos || dot_pos > equal_pos) {
			continue;
		}
		std::string app_id = trim(line.substr(0, dot_pos));
		std::string field = trim(line.substr(dot_pos + 1, equal_pos - dot_pos - 1));
		std::string value = url_decode(line.substr(equal_pos + 1));
		if (!app_id.empty() && !field.empty()) {
			loaded[app_id][field] = value;
		}
	}

	std::lock_guard<std::mutex> lock(ctx.config_mutex);
	ctx.saved_config = std::move(loaded);
	return true;
}

bool save_saved_config(ServerContext &ctx)
{
	std::map<std::string, std::map<std::string, std::string>> snapshot;
	{
		std::lock_guard<std::mutex> lock(ctx.config_mutex);
		snapshot = ctx.saved_config;
	}

	std::ofstream ofs(ctx.config_path, std::ios::out | std::ios::trunc);
	if (!ofs) {
		return false;
	}

	ofs << "# clip_web_portal saved path config\n";
	for (const auto &app_entry : snapshot) {
		for (const auto &field_entry : app_entry.second) {
			ofs << app_entry.first << "." << field_entry.first << "=" << url_encode(field_entry.second) << "\n";
		}
	}
	return static_cast<bool>(ofs);
}

std::string saved_config_json(ServerContext &ctx)
{
	std::map<std::string, std::map<std::string, std::string>> snapshot;
	{
		std::lock_guard<std::mutex> lock(ctx.config_mutex);
		snapshot = ctx.saved_config;
	}

	std::ostringstream oss;
	oss << "{";
	oss << "\"config_path\":\"" << json_escape(ctx.config_path) << "\",";
	oss << "\"values\":{";
	bool first_app = true;
	for (const auto &app_entry : snapshot) {
		if (!first_app) {
			oss << ",";
		}
		first_app = false;
		oss << "\"" << json_escape(app_entry.first) << "\":{";
		bool first_field = true;
		for (const auto &field_entry : app_entry.second) {
			if (!first_field) {
				oss << ",";
			}
			first_field = false;
			oss << "\"" << json_escape(field_entry.first) << "\":\"" << json_escape(field_entry.second) << "\"";
		}
		oss << "}";
	}
	oss << "}";
	oss << "}";
	return oss.str();
}

std::string mime_type_for_path(const std::string &path)
{
	std::string ext = to_lower(fs::path(path).extension().string());
	if (ext == ".html") return "text/html; charset=utf-8";
	if (ext == ".css") return "text/css; charset=utf-8";
	if (ext == ".js") return "application/javascript; charset=utf-8";
	if (ext == ".json") return "application/json; charset=utf-8";
	if (ext == ".txt" || ext == ".log") return "text/plain; charset=utf-8";
	if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
	if (ext == ".png") return "image/png";
	if (ext == ".gif") return "image/gif";
	if (ext == ".webp") return "image/webp";
	if (ext == ".bmp") return "image/bmp";
	return "application/octet-stream";
}

bool is_image_extension(const fs::path &path)
{
	std::string ext = to_lower(path.extension().string());
	return ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".bmp" || ext == ".gif" || ext == ".webp";
}

std::vector<std::string> collect_image_files(const std::string &dir_path)
{
	std::vector<std::string> files;
	std::error_code ec;
	if (!dir_exists(dir_path)) {
		return files;
	}

	for (fs::recursive_directory_iterator it(dir_path, ec), end; !ec && it != end; it.increment(ec)) {
		if (!it->is_regular_file(ec)) {
			continue;
		}
		if (is_image_extension(it->path())) {
			files.push_back(fs::absolute(it->path(), ec).string());
		}
	}
	std::sort(files.begin(), files.end());
	return files;
}

bool send_all(int fd, const std::string &data)
{
	size_t total = 0;
	while (total < data.size()) {
		ssize_t sent = send(fd, data.data() + total, data.size() - total, 0);
		if (sent <= 0) {
			return false;
		}
		total += static_cast<size_t>(sent);
	}
	return true;
}

bool read_http_request(int fd, HttpRequest &request)
{
	std::string raw;
	char buffer[4096];
	size_t header_end = std::string::npos;

	while (header_end == std::string::npos) {
		ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
		if (received <= 0) {
			return false;
		}
		raw.append(buffer, static_cast<size_t>(received));
		header_end = raw.find("\r\n\r\n");
		if (raw.size() > kMaxRequestBody + 8192) {
			return false;
		}
	}

	std::string header_blob = raw.substr(0, header_end);
	std::istringstream header_stream(header_blob);
	std::string line;
	if (!std::getline(header_stream, line)) {
		return false;
	}
	if (!line.empty() && line.back() == '\r') {
		line.pop_back();
	}
	std::istringstream request_line(line);
	if (!(request_line >> request.method >> request.target)) {
		return false;
	}

	size_t query_pos = request.target.find('?');
	request.path = query_pos == std::string::npos ? request.target : request.target.substr(0, query_pos);
	request.query = query_pos == std::string::npos ? "" : request.target.substr(query_pos + 1);

	while (std::getline(header_stream, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		size_t colon = line.find(':');
		if (colon == std::string::npos) {
			continue;
		}
		std::string key = to_lower(trim(line.substr(0, colon)));
		std::string value = trim(line.substr(colon + 1));
		request.headers[key] = value;
	}

	size_t content_length = 0;
	auto it = request.headers.find("content-length");
	if (it != request.headers.end()) {
		content_length = static_cast<size_t>(std::strtoul(it->second.c_str(), nullptr, 10));
		if (content_length > kMaxRequestBody) {
			return false;
		}
	}

	size_t body_offset = header_end + 4;
	request.body = raw.substr(body_offset);
	while (request.body.size() < content_length) {
		ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
		if (received <= 0) {
			return false;
		}
		request.body.append(buffer, static_cast<size_t>(received));
	}
	if (request.body.size() > content_length) {
		request.body.resize(content_length);
	}

	return true;
}

std::string http_status_text(int status)
{
	switch (status) {
	case 200: return "OK";
	case 201: return "Created";
	case 400: return "Bad Request";
	case 404: return "Not Found";
	case 405: return "Method Not Allowed";
	case 409: return "Conflict";
	case 413: return "Payload Too Large";
	case 500: return "Internal Server Error";
	default: return "OK";
	}
}

void send_response(int fd, const HttpResponse &response)
{
	std::ostringstream oss;
	oss << "HTTP/1.1 " << response.status << ' ' << http_status_text(response.status) << "\r\n";
	oss << "Content-Type: " << response.content_type << "\r\n";
	oss << "Content-Length: " << response.body.size() << "\r\n";
	oss << "Connection: close\r\n";
	oss << "Cache-Control: no-store\r\n";
	for (const auto &header : response.headers) {
		oss << header.first << ": " << header.second << "\r\n";
	}
	oss << "\r\n";
	send_all(fd, oss.str());
	send_all(fd, response.body);
}

HttpResponse json_response(int status, const std::string &body)
{
	HttpResponse response;
	response.status = status;
	response.content_type = "application/json; charset=utf-8";
	response.body = body;
	return response;
}

HttpResponse error_json(int status, const std::string &message)
{
	std::ostringstream oss;
	oss << "{"
	    << "\"error\":\"" << json_escape(message) << "\""
	    << "}";
	return json_response(status, oss.str());
}

std::string join_command(const std::vector<std::string> &command)
{
	std::ostringstream oss;
	for (size_t i = 0; i < command.size(); ++i) {
		if (i != 0) {
			oss << ' ';
		}
		oss << shell_escape(command[i]);
	}
	return oss.str();
}

void push_arg(std::vector<std::string> &command, const std::string &flag, const std::string &value)
{
	if (!value.empty()) {
		command.push_back(flag);
		command.push_back(value);
	}
}

void push_flag(std::vector<std::string> &command, const std::string &flag, bool enabled)
{
	if (enabled) {
		command.push_back(flag);
	}
}

std::string form_value(const std::map<std::string, std::string> &form, const std::string &key, const std::string &fallback = "")
{
	auto it = form.find(key);
	if (it == form.end()) {
		return fallback;
	}
	return trim(it->second);
}

bool is_live_mode_value(const std::string &value)
{
	std::string mode = to_lower(trim(value));
	return mode == "live" || mode == "0";
}

bool form_bool(const std::map<std::string, std::string> &form, const std::string &key)
{
	std::string value = to_lower(form_value(form, key));
	return value == "1" || value == "true" || value == "on" || value == "yes";
}

std::optional<std::string> require_field(const std::map<std::string, std::string> &form, const std::string &key, const std::string &label)
{
	std::string value = form_value(form, key);
	if (value.empty()) {
		return "缺少参数: " + label;
	}
	return std::nullopt;
}

std::string make_job_id(ServerContext &ctx)
{
	int counter = ++ctx.job_counter;
	std::ostringstream oss;
	oss << timestamp_for_id() << "_" << std::setw(4) << std::setfill('0') << counter;
	return oss.str();
}

std::shared_ptr<Job> get_job(ServerContext &ctx, const std::string &id)
{
	std::lock_guard<std::mutex> lock(ctx.jobs_mutex);
	auto it = ctx.jobs_by_id.find(id);
	if (it == ctx.jobs_by_id.end()) {
		return nullptr;
	}
	return it->second;
}

void store_job(ServerContext &ctx, const std::shared_ptr<Job> &job)
{
	std::lock_guard<std::mutex> lock(ctx.jobs_mutex);
	ctx.jobs_by_id[job->id] = job;
	ctx.job_order.push_back(job->id);
}

std::vector<std::shared_ptr<Job>> list_jobs(ServerContext &ctx)
{
	std::vector<std::shared_ptr<Job>> jobs;
	std::lock_guard<std::mutex> lock(ctx.jobs_mutex);
	for (auto it = ctx.job_order.rbegin(); it != ctx.job_order.rend(); ++it) {
		auto found = ctx.jobs_by_id.find(*it);
		if (found != ctx.jobs_by_id.end()) {
			jobs.push_back(found->second);
		}
	}
	return jobs;
}

std::vector<std::shared_ptr<Job>> find_active_jobs_by_app(ServerContext &ctx, const std::string &app_id, const std::string &exclude_job_id = "")
{
	std::vector<std::shared_ptr<Job>> matches;
	std::lock_guard<std::mutex> lock(ctx.jobs_mutex);
	for (const auto &entry : ctx.jobs_by_id) {
		const auto &job = entry.second;
		if (!job || job->app_id != app_id) {
			continue;
		}
		if (!exclude_job_id.empty() && job->id == exclude_job_id) {
			continue;
		}
		if (can_stop_status(job->status)) {
			matches.push_back(job);
		}
	}
	return matches;
}

bool wait_jobs_stopped(const std::vector<std::shared_ptr<Job>> &jobs, int timeout_ms)
{
	const int sleep_ms = 100;
	int elapsed_ms = 0;

	while (elapsed_ms <= timeout_ms) {
		bool all_done = true;
		for (const auto &job : jobs) {
			if (job && !is_terminal_status(job->status)) {
				all_done = false;
				break;
			}
		}
		if (all_done) {
			return true;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
		elapsed_ms += sleep_ms;
	}

	return false;
}

bool stop_conflicting_jobs(ServerContext &ctx, const std::string &app_id, std::string &message, std::vector<std::string> &stopped_job_ids)
{
	std::vector<std::shared_ptr<Job>> conflicts = find_active_jobs_by_app(ctx, app_id);
	if (conflicts.empty()) {
		return true;
	}

	for (const auto &job : conflicts) {
		std::string stop_message;
		if (!stop_job_process(job, false, stop_message)) {
			message = "无法停止旧任务 " + job->id + ": " + stop_message;
			return false;
		}
		stopped_job_ids.push_back(job->id);
	}

	if (!wait_jobs_stopped(conflicts, 3000)) {
		for (const auto &job : conflicts) {
			if (job && !is_terminal_status(job->status)) {
				std::string stop_message;
				if (!stop_job_process(job, true, stop_message)) {
					message = "无法强制停止旧任务 " + job->id + ": " + stop_message;
					return false;
				}
			}
		}
		if (!wait_jobs_stopped(conflicts, 2000)) {
			message = "旧任务仍在停止中，请稍后重试";
			return false;
		}
	}

	std::ostringstream oss;
	oss << "已停止同类旧任务:";
	for (size_t i = 0; i < stopped_job_ids.size(); ++i) {
		oss << (i == 0 ? " " : ", ") << stopped_job_ids[i];
	}
	message = oss.str();
	return true;
}

std::string gallery_manifest_json(const Job &job)
{
	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"type\": \"gallery\",\n";
	oss << "  \"app_id\": \"" << json_escape(job.app_id) << "\",\n";
	oss << "  \"title\": \"" << json_escape(job.title) << "\",\n";
	if (!job.query_text.empty()) {
		oss << "  \"query_text\": \"" << json_escape(job.query_text) << "\",\n";
	}
	if (!job.image_path.empty()) {
		oss << "  \"image_path\": \"" << json_escape(job.image_path) << "\",\n";
	}
	if (!job.output_dir.empty()) {
		oss << "  \"output_dir\": \"" << json_escape(job.output_dir) << "\",\n";
	}
	oss << "  \"items\": [\n";
	for (size_t i = 0; i < job.gallery_files.size(); ++i) {
		oss << "    {\n";
		oss << "      \"rank\": " << (i + 1) << ",\n";
		oss << "      \"image_path\": \"" << json_escape(job.gallery_files[i]) << "\"\n";
		oss << "    }" << (i + 1 == job.gallery_files.size() ? "" : ",") << "\n";
	}
	oss << "  ]\n";
	oss << "}\n";
	return oss.str();
}

std::string retrieval_manifest_json(const Job &job, const std::vector<std::tuple<int, std::string, double, double>> &items)
{
	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"type\": \"image_retrieval\",\n";
	oss << "  \"query_text\": \"" << json_escape(job.query_text) << "\",\n";
	oss << "  \"top_k\": " << items.size() << ",\n";
	oss << "  \"items\": [\n";
	for (size_t i = 0; i < items.size(); ++i) {
		oss << "    {\n";
		oss << "      \"rank\": " << std::get<0>(items[i]) << ",\n";
		oss << "      \"image_path\": \"" << json_escape(std::get<1>(items[i])) << "\",\n";
		oss << "      \"score_raw\": " << std::fixed << std::setprecision(8) << std::get<2>(items[i]) << ",\n";
		oss << "      \"probability\": " << std::fixed << std::setprecision(8) << (std::get<3>(items[i]) / 100.0) << ",\n";
		oss << "      \"probability_percent\": " << std::fixed << std::setprecision(4) << std::get<3>(items[i]) << "\n";
		oss << "    }" << (i + 1 == items.size() ? "" : ",") << "\n";
	}
	oss << "  ]\n";
	oss << "}\n";
	return oss.str();
}

std::string search_manifest_json(const Job &job, const std::vector<std::pair<std::string, double>> &items)
{
	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"type\": \"image_search\",\n";
	oss << "  \"reference_image\": \"" << json_escape(job.reference_image_path) << "\",\n";
	oss << "  \"top_k\": " << items.size() << ",\n";
	oss << "  \"items\": [\n";
	for (size_t i = 0; i < items.size(); ++i) {
		oss << "    {\n";
		oss << "      \"rank\": " << (i + 1) << ",\n";
		oss << "      \"image_path\": \"" << json_escape(items[i].first) << "\",\n";
		oss << "      \"score\": " << std::fixed << std::setprecision(8) << items[i].second << "\n";
		oss << "    }" << (i + 1 == items.size() ? "" : ",") << "\n";
	}
	oss << "  ]\n";
	oss << "}\n";
	return oss.str();
}

std::string classification_manifest_json(const Job &job, const std::vector<std::tuple<int, std::string, double, double>> &items)
{
	std::ostringstream oss;
	oss << "{\n";
	oss << "  \"type\": \"image_classification\",\n";
	oss << "  \"image_path\": \"" << json_escape(job.image_path) << "\",\n";
	oss << "  \"top_k\": " << items.size() << ",\n";
	oss << "  \"items\": [\n";
	for (size_t i = 0; i < items.size(); ++i) {
		oss << "    {\n";
		oss << "      \"rank\": " << std::get<0>(items[i]) << ",\n";
		oss << "      \"label\": \"" << json_escape(std::get<1>(items[i])) << "\",\n";
		oss << "      \"score_raw\": " << std::fixed << std::setprecision(8) << std::get<2>(items[i]) << ",\n";
		oss << "      \"probability\": " << std::fixed << std::setprecision(8) << (std::get<3>(items[i]) / 100.0) << ",\n";
		oss << "      \"probability_percent\": " << std::fixed << std::setprecision(4) << std::get<3>(items[i]) << "\n";
		oss << "    }" << (i + 1 == items.size() ? "" : ",") << "\n";
	}
	oss << "  ]\n";
	oss << "}\n";
	return oss.str();
}

void finalize_retrieval_outputs(const std::shared_ptr<Job> &job)
{
	std::vector<std::tuple<int, std::string, double, double>> items;
	std::regex pattern("^\\s*\\[<(.+)>: \\(score: ([^\\)]+)\\), \\(logits: ([^%]+)%\\)\\]\\s*$");
	std::smatch match;
	std::istringstream input(read_file(job->stdout_path));
	std::string line;
	int rank = 1;

	while (std::getline(input, line)) {
		if (std::regex_search(line, match, pattern) && match.size() == 4) {
			items.emplace_back(rank++, trim(match[1].str()), std::strtod(match[2].str().c_str(), nullptr), std::strtod(match[3].str().c_str(), nullptr));
		}
	}
	if (!items.empty()) {
		write_text_file(job->result_json_path, retrieval_manifest_json(*job, items));
	}
}

void finalize_search_outputs(const std::shared_ptr<Job> &job)
{
	std::vector<std::pair<std::string, double>> items;
	std::regex pattern("^\\s*\\[(.+):\\s+([-+0-9.eE]+)\\]\\s*$");
	std::smatch match;
	std::istringstream input(read_file(job->stdout_path));
	std::string line;

	while (std::getline(input, line)) {
		if (std::regex_search(line, match, pattern) && match.size() == 3) {
			items.emplace_back(trim(match[1].str()), std::strtod(match[2].str().c_str(), nullptr));
		}
	}
	if (!items.empty()) {
		write_text_file(job->result_json_path, search_manifest_json(*job, items));
	}
}

void finalize_classification_outputs(const std::shared_ptr<Job> &job)
{
	std::vector<std::tuple<int, std::string, double, double>> items;
	std::regex pattern("^\\s*\\[<(.+)>: \\(score: ([^\\)]+)\\), \\(logits: ([^%]+)%\\)\\]\\s*$");
	std::smatch match;
	std::istringstream input(read_file(job->stdout_path));
	std::string line;
	int rank = 1;

	while (std::getline(input, line)) {
		if (std::regex_search(line, match, pattern) && match.size() == 4) {
			items.emplace_back(rank++, trim(match[1].str()), std::strtod(match[2].str().c_str(), nullptr), std::strtod(match[3].str().c_str(), nullptr));
		}
	}
	if (!items.empty()) {
		write_text_file(job->result_json_path, classification_manifest_json(*job, items));
	}
}

void finalize_job_outputs(const std::shared_ptr<Job> &job)
{
	if (!job) {
		return;
	}
	if (!job->output_dir.empty()) {
		job->gallery_files = collect_image_files(job->output_dir);
	}
	if (job->app_id == "clip_retrieval") {
		finalize_retrieval_outputs(job);
	} else if (job->app_id == "clip_search") {
		finalize_search_outputs(job);
	} else if (job->app_id == "clip_classification") {
		finalize_classification_outputs(job);
	} else if ((job->app_id == "clip_live" || job->app_id == "clipseg") &&
		job->run_mode == "file" &&
		!job->result_json_path.empty()) {
		write_text_file(job->result_json_path, gallery_manifest_json(*job));
	}
}

bool stop_job_process(const std::shared_ptr<Job> &job, bool force, std::string &message)
{
	if (!job) {
		message = "任务不存在";
		return false;
	}

	if (is_terminal_status(job->status)) {
		message = "任务已经结束";
		return false;
	}

	job->stop_requested = true;
	job->stop_signal = force ? SIGKILL : SIGTERM;

	if (job->status == JobStatus::Queued) {
		job->status = JobStatus::Stopped;
		job->status_message = "任务在启动前已取消";
		job->finished_at = now_local_string();
		job->exit_code = 0;
		message = "任务已在启动前取消";
		return true;
	}

	if (job->process_group_id <= 0 && job->pid <= 0) {
		job->status = JobStatus::Stopping;
		job->status_message = "等待任务进程就绪后停止";
		message = "停止请求已记录";
		return true;
	}

	bool sent = false;
	if (job->process_group_id > 0) {
		if (kill(-job->process_group_id, job->stop_signal) == 0) {
			sent = true;
		} else if (errno != ESRCH) {
			message = std::string("发送进程组停止信号失败: ") + strerror(errno);
			return false;
		}
	}
	if (job->pid > 0) {
		if (kill(job->pid, job->stop_signal) == 0) {
			sent = true;
		} else if (errno != ESRCH) {
			message = std::string("发送主进程停止信号失败: ") + strerror(errno);
			return false;
		}
	}
	if (!sent) {
		job->status_message = "任务进程已退出";
		message = "任务进程已退出";
		return true;
	}

	job->status = JobStatus::Stopping;
	job->status_message = force ? "已发送强制停止信号" : "已发送停止信号";
	message = job->status_message;
	return true;
}

void run_job_process(const std::shared_ptr<Job> &job)
{
	if (job->stop_requested) {
		job->status = JobStatus::Stopped;
		job->finished_at = now_local_string();
		job->status_message = "任务在启动前已取消";
		job->exit_code = 0;
		return;
	}

	job->status = JobStatus::Running;
	job->started_at = now_local_string();
	job->status_message = "任务运行中";

	pid_t pid = fork();
	if (pid < 0) {
		job->status = JobStatus::Failed;
		job->exit_code = errno;
		job->finished_at = now_local_string();
		job->status_message = "fork 失败";
		return;
	}

	if (pid == 0) {
		setpgid(0, 0);
		int stdout_fd = open(job->stdout_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
		int stderr_fd = open(job->stderr_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);

		if (stdout_fd >= 0) {
			dup2(stdout_fd, STDOUT_FILENO);
			close(stdout_fd);
		}
		if (stderr_fd >= 0) {
			dup2(stderr_fd, STDERR_FILENO);
			close(stderr_fd);
		}

		if (!job->working_dir.empty()) {
			chdir(job->working_dir.c_str());
		}

		std::vector<char *> argv;
		argv.reserve(job->command.size() + 1);
		for (const auto &part : job->command) {
			argv.push_back(const_cast<char *>(part.c_str()));
		}
		argv.push_back(nullptr);

		execv(argv[0], argv.data());
		dprintf(STDERR_FILENO, "execv failed for %s: %s\n", argv[0], strerror(errno));
		_exit(127);
	}

	job->pid = pid;
	job->process_group_id = pid;
	setpgid(pid, pid);

	if (job->stop_requested) {
		std::string ignored;
		stop_job_process(job, job->stop_signal == SIGKILL, ignored);
	}

	int wait_status = 0;
	if (waitpid(pid, &wait_status, 0) < 0) {
		job->status = JobStatus::Failed;
		job->exit_code = errno;
		job->finished_at = now_local_string();
		job->status_message = "waitpid 失败";
		return;
	}

	if (WIFEXITED(wait_status)) {
		job->exit_code = WEXITSTATUS(wait_status);
	} else if (WIFSIGNALED(wait_status)) {
		job->exit_code = 128 + WTERMSIG(wait_status);
	} else {
		job->exit_code = -1;
	}

	job->pid = -1;
	job->process_group_id = -1;
	job->finished_at = now_local_string();
	if (job->stop_requested || (WIFSIGNALED(wait_status) && (WTERMSIG(wait_status) == SIGTERM || WTERMSIG(wait_status) == SIGINT || WTERMSIG(wait_status) == SIGKILL))) {
		job->status = JobStatus::Stopped;
		job->status_message = "任务已停止";
		finalize_job_outputs(job);
	} else if (job->exit_code == 0) {
		job->status = JobStatus::Succeeded;
		job->status_message = "任务完成";
		finalize_job_outputs(job);
	} else {
		job->status = JobStatus::Failed;
		job->status_message = "任务失败";
	}
}

std::optional<Job> build_job(const std::map<std::string, std::string> &form, ServerContext &ctx, std::string &error)
{
	const std::string app_id = form_value(form, "app_id");
	if (app_id.empty()) {
		error = "缺少参数: app_id";
		return std::nullopt;
	}

	Job job;
	job.id = make_job_id(ctx);
	job.app_id = app_id;
	job.created_at = now_local_string();
	job.job_dir = fs::absolute(fs::path(ctx.job_root) / job.id).string();
	job.stdout_path = (fs::path(job.job_dir) / "stdout.log").string();
	job.stderr_path = (fs::path(job.job_dir) / "stderr.log").string();
	job.result_json_path = (fs::path(job.job_dir) / "result.json").string();
	job.txt_result_path = (fs::path(job.job_dir) / "result.txt").string();
	job.output_dir = (fs::path(job.job_dir) / "output").string();

	if (!ensure_directory(job.job_dir)) {
		error = "无法创建任务目录: " + job.job_dir;
		return std::nullopt;
	}

	auto missing = [&](const std::string &key, const std::string &label) -> bool {
		auto v = require_field(form, key, label);
		if (v.has_value()) {
			error = *v;
			return true;
		}
		return false;
	};

	if (app_id == "clip_retrieval") {
		if (missing("img_enc_model", "图像编码模型")) return std::nullopt;
		if (missing("text_enc_model", "文本编码模型")) return std::nullopt;
		if (missing("text_embedded_weight_path", "文本嵌入权重")) return std::nullopt;
		if (missing("vocab_path", "tokenizer.json")) return std::nullopt;
		if (missing("text", "检索文本")) return std::nullopt;
		if (missing("image_list", "图片列表文件")) return std::nullopt;
		job.title = "文搜图";
		job.query_text = form_value(form, "text");
		job.image_list_path = form_value(form, "image_list");
		job.working_dir = ctx.clip_dir;
		job.command = {
			(fs::path(ctx.clip_dir) / "test_clip_image_retrieval").string(),
			"--img_enc_model", form_value(form, "img_enc_model"),
			"--text_enc_model", form_value(form, "text_enc_model"),
			"--text_embedded_weight_path", form_value(form, "text_embedded_weight_path"),
			"--vocab_path", form_value(form, "vocab_path"),
			"--text", job.query_text,
			"--image_list", job.image_list_path,
			"--save_result", job.txt_result_path,
			"--result_json", job.result_json_path,
			"--top_k", form_value(form, "top_k", "8"),
			"--batch_num", form_value(form, "batch_num", "1"),
			"--log_level", form_value(form, "log_level", "2"),
		};
		push_arg(job.command, "--work_dir", form_value(form, "work_dir"));
		push_arg(job.command, "--nvp_affinity", form_value(form, "nvp_affinity"));
		push_flag(job.command, "--paddingcrop", form_bool(form, "paddingcrop"));
	} else if (app_id == "clip_search") {
		if (missing("img_enc_model", "图像编码模型")) return std::nullopt;
		if (missing("ref_image", "参考图")) return std::nullopt;
		if (missing("image_list", "图片列表文件")) return std::nullopt;
		job.title = "图搜图";
		job.reference_image_path = form_value(form, "ref_image");
		job.image_list_path = form_value(form, "image_list");
		job.working_dir = ctx.clip_dir;
		job.command = {
			(fs::path(ctx.clip_dir) / "test_clip_image_search").string(),
			"--img_enc_model", form_value(form, "img_enc_model"),
			"--ref_image", job.reference_image_path,
			"--image_list", job.image_list_path,
			"--save_result", job.txt_result_path,
			"--result_json", job.result_json_path,
			"--top_k", form_value(form, "top_k", "8"),
			"--batch_num", form_value(form, "batch_num", "1"),
			"--log_level", form_value(form, "log_level", "2"),
		};
		push_arg(job.command, "--work_dir", form_value(form, "work_dir"));
		push_arg(job.command, "--nvp_affinity", form_value(form, "nvp_affinity"));
		push_flag(job.command, "--paddingcrop", form_bool(form, "paddingcrop"));
		push_flag(job.command, "--dis_auto_odfc", form_bool(form, "dis_auto_odfc"));
	} else if (app_id == "clip_classification") {
		if (missing("img_enc_model", "图像编码模型")) return std::nullopt;
		if (missing("text_enc_model", "文本编码模型")) return std::nullopt;
		if (missing("text_embedded_weight_path", "文本嵌入权重")) return std::nullopt;
		if (missing("vocab_path", "tokenizer.json")) return std::nullopt;
		if (missing("text_list", "分类文本列表")) return std::nullopt;
		if (missing("image_path", "图片路径")) return std::nullopt;
		job.title = "图像分类";
		job.image_path = form_value(form, "image_path");
		job.prompt_list_path = form_value(form, "text_list");
		job.working_dir = ctx.clip_dir;
		job.command = {
			(fs::path(ctx.clip_dir) / "test_clip_image_classification").string(),
			"--img_enc_model", form_value(form, "img_enc_model"),
			"--text_enc_model", form_value(form, "text_enc_model"),
			"--text_embedded_weight_path", form_value(form, "text_embedded_weight_path"),
			"--text_list", job.prompt_list_path,
			"--vocab_path", form_value(form, "vocab_path"),
			"--image_path", job.image_path,
			"--result_json", job.result_json_path,
			"--top_k", form_value(form, "top_k", "5"),
			"--batch_num", form_value(form, "batch_num", "1"),
			"--log_level", form_value(form, "log_level", "2"),
		};
		push_arg(job.command, "--nvp_affinity", form_value(form, "nvp_affinity"));
		push_flag(job.command, "--paddingcrop", form_bool(form, "paddingcrop"));
	} else if (app_id == "clip_live") {
		if (missing("img_enc_model", "图像编码模型")) return std::nullopt;
		if (missing("text_enc_model", "文本编码模型")) return std::nullopt;
		if (missing("text_embedded_weight_path", "文本嵌入权重")) return std::nullopt;
		if (missing("vocab_path", "tokenizer.json")) return std::nullopt;
		if (missing("text", "匹配文本")) return std::nullopt;
		job.run_mode = is_live_mode_value(form_value(form, "run_mode", "file")) ? "live" : "file";
		job.draw_mode = to_lower(form_value(form, "draw_mode", "stream"));
		job.stream_id = form_value(form, "stream_id", "0");
		job.canvas_id = form_value(form, "canvas_id", "0");
		if (job.run_mode == "file" && missing("image_path", "图片目录")) return std::nullopt;
		if (job.run_mode == "live" && job.draw_mode != "vout" && job.draw_mode != "stream") {
			error = "live mode 下 draw_mode 仅支持 vout 或 stream";
			return std::nullopt;
		}
		job.title = job.run_mode == "live" ? "CLIP Live (live)" : "CLIP Live (file)";
		job.query_text = form_value(form, "text");
		job.image_path = form_value(form, "image_path");
		job.working_dir = ctx.clip_dir;
		job.command = {
			(fs::path(ctx.clip_dir) / "test_clip_live").string(),
			"--img_enc_model", form_value(form, "img_enc_model"),
			"--text_enc_model", form_value(form, "text_enc_model"),
			"--text_embedded_weight_path", form_value(form, "text_embedded_weight_path"),
			"--vocab_path", form_value(form, "vocab_path"),
			"--text", job.query_text,
			"--threshold", form_value(form, "threshold", "0.28"),
			"--log_level", form_value(form, "log_level", "2"),
		};
		if (job.run_mode == "live") {
			job.output_dir.clear();
			push_arg(job.command, "--mode", "0");
			push_arg(job.command, "--draw_mode", job.draw_mode == "vout" ? "0" : "1");
			push_arg(job.command, "--canvas_id", job.canvas_id);
			if (job.draw_mode == "stream") {
				push_arg(job.command, "--stream_id", job.stream_id);
			}
		} else {
			ensure_directory(job.output_dir);
			push_arg(job.command, "--image_path", job.image_path);
			push_arg(job.command, "--output_dir", job.output_dir);
			push_arg(job.command, "--mode", "1");
			push_arg(job.command, "--draw_mode", "2");
		}
	} else if (app_id == "clipseg") {
		if (missing("img_enc_model", "图像编码模型")) return std::nullopt;
		if (missing("text_enc_model", "文本编码模型")) return std::nullopt;
		if (missing("decoder_model", "解码器模型")) return std::nullopt;
		if (missing("text_embedded_weight_path", "文本嵌入权重")) return std::nullopt;
		if (missing("vocab_path", "tokenizer.json")) return std::nullopt;
		if (missing("text", "分割文本")) return std::nullopt;
		job.run_mode = is_live_mode_value(form_value(form, "run_mode", "file")) ? "live" : "file";
		job.draw_mode = to_lower(form_value(form, "draw_mode", "stream"));
		job.stream_id = form_value(form, "stream_id", "0");
		job.canvas_id = form_value(form, "canvas_id", "0");
		if (job.run_mode == "file" && missing("image_path", "图片目录")) return std::nullopt;
		if (job.run_mode == "live" && job.draw_mode != "vout" && job.draw_mode != "stream") {
			error = "live mode 下 draw_mode 仅支持 vout 或 stream";
			return std::nullopt;
		}
		job.title = job.run_mode == "live" ? "CLIPSeg (live)" : "CLIPSeg (file)";
		job.query_text = form_value(form, "text");
		job.image_path = form_value(form, "image_path");
		job.working_dir = ctx.clipseg_dir;
				job.command = {
			(fs::path(ctx.clipseg_dir) / "test_clipseg").string(),
			"--img_enc_model", form_value(form, "img_enc_model"),
			"--text_enc_model", form_value(form, "text_enc_model"),
			"--decoder_model", form_value(form, "decoder_model"),
			"--text_embedded_weight_path", form_value(form, "text_embedded_weight_path"),
			"--vocab_path", form_value(form, "vocab_path"),
			"--text", job.query_text,
			"--log_level", form_value(form, "log_level", "2"),
		};
		if (job.run_mode == "live") {
			job.output_dir.clear();
			push_arg(job.command, "--mode", "0");
			push_arg(job.command, "--draw_mode", job.draw_mode == "vout" ? "0" : "1");
			push_arg(job.command, "--canvas_id", job.canvas_id);
			if (job.draw_mode == "stream") {
				push_arg(job.command, "--stream_id", job.stream_id);
			}
		} else {
			ensure_directory(job.output_dir);
			push_arg(job.command, "--image_path", job.image_path);
			push_arg(job.command, "--output_dir", job.output_dir);
			push_arg(job.command, "--mode", "1");
			push_arg(job.command, "--draw_mode", "2");
		}
		push_flag(job.command, "--enable_crop", form_bool(form, "enable_crop"));
	} else {
		error = "不支持的 app_id: " + app_id;
		return std::nullopt;
	}

	if (!file_exists(job.command.front())) {
		error = "可执行文件不存在: " + job.command.front();
		return std::nullopt;
	}

	job.command_display = join_command(job.command);
	return job;
}

std::string job_summary_json(const Job &job)
{
	std::ostringstream oss;
	oss << "{";
	oss << "\"id\":\"" << json_escape(job.id) << "\",";
	oss << "\"app_id\":\"" << json_escape(job.app_id) << "\",";
	oss << "\"title\":\"" << json_escape(job.title) << "\",";
	oss << "\"status\":\"" << json_escape(status_to_string(job.status)) << "\",";
	oss << "\"status_message\":\"" << json_escape(job.status_message) << "\",";
	oss << "\"created_at\":\"" << json_escape(job.created_at) << "\",";
	oss << "\"started_at\":\"" << json_escape(job.started_at) << "\",";
	oss << "\"finished_at\":\"" << json_escape(job.finished_at) << "\",";
	oss << "\"exit_code\":" << job.exit_code << ",";
	oss << "\"pid\":" << job.pid << ",";
	oss << "\"process_group_id\":" << job.process_group_id << ",";
	oss << "\"can_stop\":" << (can_stop_status(job.status) ? "true" : "false") << ",";
	oss << "\"auto_stopped_count\":" << job.auto_stopped_job_ids.size() << ",";
	oss << "\"command_display\":\"" << json_escape(job.command_display) << "\",";
	oss << "\"has_result_json\":" << (file_exists(job.result_json_path) ? "true" : "false") << ",";
	oss << "\"gallery_count\":" << job.gallery_files.size();
	oss << "}";
	return oss.str();
}

std::string job_detail_json(const Job &job)
{
	std::ostringstream oss;
	oss << "{";
	oss << "\"id\":\"" << json_escape(job.id) << "\",";
	oss << "\"app_id\":\"" << json_escape(job.app_id) << "\",";
	oss << "\"title\":\"" << json_escape(job.title) << "\",";
	oss << "\"status\":\"" << json_escape(status_to_string(job.status)) << "\",";
	oss << "\"status_message\":\"" << json_escape(job.status_message) << "\",";
	oss << "\"created_at\":\"" << json_escape(job.created_at) << "\",";
	oss << "\"started_at\":\"" << json_escape(job.started_at) << "\",";
	oss << "\"finished_at\":\"" << json_escape(job.finished_at) << "\",";
	oss << "\"exit_code\":" << job.exit_code << ",";
	oss << "\"pid\":" << job.pid << ",";
	oss << "\"process_group_id\":" << job.process_group_id << ",";
	oss << "\"stop_requested\":" << (job.stop_requested ? "true" : "false") << ",";
	oss << "\"can_stop\":" << (can_stop_status(job.status) ? "true" : "false") << ",";
	oss << "\"auto_stopped_job_ids\":[";
	for (size_t i = 0; i < job.auto_stopped_job_ids.size(); ++i) {
		if (i != 0) {
			oss << ",";
		}
		oss << "\"" << json_escape(job.auto_stopped_job_ids[i]) << "\"";
	}
	oss << "],";
	oss << "\"command_display\":\"" << json_escape(job.command_display) << "\",";
	oss << "\"stop_url\":\"/api/jobs/" << json_escape(job.id) << "/stop\",";
	oss << "\"stdout_url\":\"/api/jobs/" << json_escape(job.id) << "/stdout\",";
	oss << "\"stderr_url\":\"/api/jobs/" << json_escape(job.id) << "/stderr\",";
	oss << "\"result_url\":\"/api/jobs/" << json_escape(job.id) << "/result\",";
	oss << "\"output_dir\":\"" << json_escape(job.output_dir) << "\",";
	oss << "\"job_dir\":\"" << json_escape(job.job_dir) << "\",";
	oss << "\"run_mode\":\"" << json_escape(job.run_mode) << "\",";
	oss << "\"draw_mode\":\"" << json_escape(job.draw_mode) << "\",";
	oss << "\"stream_id\":\"" << json_escape(job.stream_id) << "\",";
	oss << "\"canvas_id\":\"" << json_escape(job.canvas_id) << "\",";
	oss << "\"query_text\":\"" << json_escape(job.query_text) << "\",";
	oss << "\"image_path\":\"" << json_escape(job.image_path) << "\",";
	oss << "\"reference_image_path\":\"" << json_escape(job.reference_image_path) << "\",";
	oss << "\"image_list_path\":\"" << json_escape(job.image_list_path) << "\",";
	oss << "\"prompt_list_path\":\"" << json_escape(job.prompt_list_path) << "\",";
	oss << "\"gallery_files\":[";
	for (size_t i = 0; i < job.gallery_files.size(); ++i) {
		if (i != 0) {
			oss << ",";
		}
		oss << "\"" << json_escape(job.gallery_files[i]) << "\"";
	}
	oss << "]";
	oss << "}";
	return oss.str();
}

HttpResponse serve_static_file(const std::string &path)
{
	if (!file_exists(path)) {
		return error_json(404, "文件不存在");
	}
	HttpResponse response;
	response.status = 200;
	response.content_type = mime_type_for_path(path);
	response.body = read_file(path, true);
	return response;
}

HttpResponse handle_get_jobs(ServerContext &ctx)
{
	std::vector<std::shared_ptr<Job>> jobs = list_jobs(ctx);
	std::ostringstream oss;
	oss << "{\"jobs\":[";
	for (size_t i = 0; i < jobs.size(); ++i) {
		if (i != 0) {
			oss << ",";
		}
		oss << job_summary_json(*jobs[i]);
	}
	oss << "]}";
	return json_response(200, oss.str());
}

HttpResponse handle_get_job_detail(ServerContext &ctx, const std::string &job_id)
{
	auto job = get_job(ctx, job_id);
	if (!job) {
		return error_json(404, "任务不存在");
	}
	return json_response(200, job_detail_json(*job));
}

HttpResponse handle_get_job_artifact(ServerContext &ctx, const std::string &job_id, const std::string &kind)
{
	auto job = get_job(ctx, job_id);
	if (!job) {
		return error_json(404, "任务不存在");
	}

	std::string path;
	std::string content_type = "text/plain; charset=utf-8";
	if (kind == "stdout") {
		path = job->stdout_path;
	} else if (kind == "stderr") {
		path = job->stderr_path;
	} else if (kind == "result") {
		path = job->result_json_path;
		content_type = "application/json; charset=utf-8";
	} else {
		return error_json(404, "未知任务产物");
	}

	if (!file_exists(path)) {
		return error_json(404, "任务产物不存在");
	}

	HttpResponse response;
	response.status = 200;
	response.content_type = content_type;
	response.body = read_file(path, kind == "result");
	return response;
}

HttpResponse handle_get_file(const HttpRequest &request)
{
	auto query = parse_urlencoded(request.query);
	std::string path = form_value(query, "path");
	if (path.empty()) {
		return error_json(400, "缺少参数: path");
	}
	if (path[0] != '/') {
		return error_json(400, "仅支持绝对路径");
	}
	if (!file_exists(path)) {
		return error_json(404, "文件不存在");
	}
	return serve_static_file(path);
}

HttpResponse handle_get_capabilities(ServerContext &ctx)
{
	size_t running_count = 0;
	size_t stopping_count = 0;
	for (const auto &job : list_jobs(ctx)) {
		if (job->status == JobStatus::Running) {
			++running_count;
		} else if (job->status == JobStatus::Stopping) {
			++stopping_count;
		}
	}

	std::ostringstream oss;
	oss << "{";
	oss << "\"clip_dir\":\"" << json_escape(ctx.clip_dir) << "\",";
	oss << "\"clipseg_dir\":\"" << json_escape(ctx.clipseg_dir) << "\",";
	oss << "\"job_root\":\"" << json_escape(ctx.job_root) << "\",";
	oss << "\"web_root\":\"" << json_escape(ctx.web_root) << "\",";
	oss << "\"config_path\":\"" << json_escape(ctx.config_path) << "\",";
	oss << "\"running_count\":" << running_count << ",";
	oss << "\"stopping_count\":" << stopping_count << ",";
	oss << "\"apps\":["
		    "{\"id\":\"clip_retrieval\",\"title\":\"文搜图\"},"
		    "{\"id\":\"clip_search\",\"title\":\"图搜图\"},"
		    "{\"id\":\"clip_classification\",\"title\":\"图像分类\"},"
		    "{\"id\":\"clip_live\",\"title\":\"CLIP Live\"},"
		    "{\"id\":\"clipseg\",\"title\":\"CLIPSeg\"}"
	    "]";
	oss << "}";
	return json_response(200, oss.str());
}

HttpResponse handle_get_config(ServerContext &ctx)
{
	return json_response(200, saved_config_json(ctx));
}

HttpResponse handle_save_config(ServerContext &ctx, const HttpRequest &request)
{
	std::string content_type = to_lower(form_value(request.headers, "content-type"));
	if (content_type.find("application/x-www-form-urlencoded") == std::string::npos) {
		return error_json(400, "仅支持 application/x-www-form-urlencoded");
	}

	auto form = parse_urlencoded(request.body);
	std::string app_id = form_value(form, "app_id");
	if (app_id.empty()) {
		return error_json(400, "缺少参数: app_id");
	}

	std::map<std::string, std::string> values;
	for (const auto &entry : form) {
		if (entry.first == "app_id") {
			continue;
		}
		values[entry.first] = entry.second;
	}

	{
		std::lock_guard<std::mutex> lock(ctx.config_mutex);
		ctx.saved_config[app_id] = values;
	}
	if (!save_saved_config(ctx)) {
		return error_json(500, "保存配置文件失败");
	}

	std::ostringstream oss;
	oss << "{"
	    << "\"saved\":true,"
	    << "\"app_id\":\"" << json_escape(app_id) << "\","
	    << "\"config\":" << saved_config_json(ctx)
	    << "}";
	return json_response(200, oss.str());
}

HttpResponse handle_create_job(ServerContext &ctx, const HttpRequest &request)
{
	std::string content_type = to_lower(form_value(request.headers, "content-type"));
	if (content_type.find("application/x-www-form-urlencoded") == std::string::npos) {
		return error_json(400, "仅支持 application/x-www-form-urlencoded");
	}

	auto form = parse_urlencoded(request.body);
	std::string error;
	auto job_opt = build_job(form, ctx, error);
	if (!job_opt.has_value()) {
		return error_json(400, error);
	}

	auto job = std::make_shared<Job>(std::move(job_opt.value()));
	std::vector<std::string> stopped_job_ids;
	std::string stop_message;
	if (!stop_conflicting_jobs(ctx, job->app_id, stop_message, stopped_job_ids)) {
		return error_json(409, stop_message);
	}
	job->auto_stopped_job_ids = stopped_job_ids;
	if (!stopped_job_ids.empty()) {
		job->status_message = stop_message;
	}
	store_job(ctx, job);

	std::thread([job]() {
		run_job_process(job);
	}).detach();

	std::ostringstream oss;
	oss << "{"
	    << "\"created\":true,"
	    << "\"single_instance\":true,"
	    << "\"auto_stopped_count\":" << stopped_job_ids.size() << ","
	    << "\"auto_stopped_job_ids\":[";
	for (size_t i = 0; i < stopped_job_ids.size(); ++i) {
		if (i != 0) {
			oss << ",";
		}
		oss << "\"" << json_escape(stopped_job_ids[i]) << "\"";
	}
	oss << "],"
	    << "\"job\":" << job_detail_json(*job)
	    << "}";
	return json_response(201, oss.str());
}

HttpResponse handle_stop_job(ServerContext &ctx, const std::string &job_id, const HttpRequest &request)
{
	auto job = get_job(ctx, job_id);
	if (!job) {
		return error_json(404, "任务不存在");
	}

	bool force = false;
	if (!request.body.empty()) {
		auto form = parse_urlencoded(request.body);
		force = form_bool(form, "force");
	}

	std::string message;
	if (!stop_job_process(job, force, message)) {
		return error_json(409, message);
	}

	std::ostringstream oss;
	oss << "{"
	    << "\"stopped\":true,"
	    << "\"message\":\"" << json_escape(message) << "\","
	    << "\"job\":" << job_detail_json(*job)
	    << "}";
	return json_response(200, oss.str());
}

HttpResponse route_request(ServerContext &ctx, const HttpRequest &request)
{
	if (request.method == "GET" && request.path == "/api/jobs") {
		return handle_get_jobs(ctx);
	}
	if (request.method == "GET" && request.path == "/api/capabilities") {
		return handle_get_capabilities(ctx);
	}
	if (request.method == "GET" && request.path == "/api/config") {
		return handle_get_config(ctx);
	}
	if (request.method == "POST" && request.path == "/api/jobs") {
		return handle_create_job(ctx, request);
	}
	if (request.method == "POST" && request.path == "/api/config") {
		return handle_save_config(ctx, request);
	}
	if (request.method == "GET" && request.path == "/api/file") {
		return handle_get_file(request);
	}

	const std::string jobs_prefix = "/api/jobs/";
	if (request.method == "POST" && request.path.rfind(jobs_prefix, 0) == 0) {
		std::string rest = request.path.substr(jobs_prefix.size());
		size_t slash = rest.find('/');
		if (slash != std::string::npos) {
			std::string job_id = rest.substr(0, slash);
			std::string action = rest.substr(slash + 1);
			if (action == "stop") {
				return handle_stop_job(ctx, job_id, request);
			}
		}
	}
	if (request.method == "GET" && request.path.rfind(jobs_prefix, 0) == 0) {
		std::string rest = request.path.substr(jobs_prefix.size());
		size_t slash = rest.find('/');
		if (slash == std::string::npos) {
			return handle_get_job_detail(ctx, rest);
		}
		std::string job_id = rest.substr(0, slash);
		std::string kind = rest.substr(slash + 1);
		return handle_get_job_artifact(ctx, job_id, kind);
	}

	if (request.method != "GET") {
		return error_json(405, "Method Not Allowed");
	}

	std::string relative_path = request.path == "/" ? "/index.html" : request.path;
	if (relative_path.find("..") != std::string::npos) {
		return error_json(400, "非法路径");
	}
	fs::path static_path = fs::path(ctx.web_root) / relative_path.substr(1);
	return serve_static_file(static_path.string());
}

void handle_client(ServerContext &ctx, int client_fd)
{
	HttpRequest request;
	if (!read_http_request(client_fd, request)) {
		send_response(client_fd, error_json(400, "无法解析 HTTP 请求"));
		close(client_fd);
		return;
	}

	HttpResponse response = route_request(ctx, request);
	send_response(client_fd, response);
	close(client_fd);
}

void signal_handler(int)
{
	if (g_server_ctx != nullptr) {
		g_server_ctx->stop = true;
		if (g_server_ctx->server_fd >= 0) {
			close(g_server_ctx->server_fd);
			g_server_ctx->server_fd = -1;
		}
	}
}

void print_usage(const char *program)
{
	std::cout
		<< "Usage: " << program << " [options]\n"
		<< "  --bind <host>         Bind host, default 0.0.0.0\n"
		<< "  --port <port>         Listen port, default 8080\n"
		<< "  --clip-dir <path>     Directory containing clip executables\n"
		<< "  --clipseg-dir <path>  Directory containing clipseg executable\n"
		<< "  --web-root <path>     Static frontend directory\n"
		<< "  --job-root <path>     Job output directory\n"
		<< "  --config-file <path>  Persistent path config file\n";
}

} // namespace

int main(int argc, char **argv)
{
	ServerContext ctx;
	const fs::path cwd = fs::current_path();
	ctx.clip_dir = fs::absolute(cwd).string();
	ctx.clipseg_dir = fs::absolute(cwd / "../clipseg").string();
	ctx.web_root = fs::absolute(cwd / "web_ui").string();
	ctx.job_root = fs::absolute(cwd / "web_jobs").string();
	ctx.config_path = fs::absolute(cwd / "web_config.cfg").string();

	for (int i = 1; i < argc; ++i) {
		std::string arg = argv[i];
		auto next_value = [&](const std::string &label) -> std::string {
			if (i + 1 >= argc) {
				std::cerr << "Missing value for " << label << "\n";
				std::exit(1);
			}
			return argv[++i];
		};

		if (arg == "--bind") {
			ctx.bind_host = next_value(arg);
		} else if (arg == "--port") {
			ctx.port = std::atoi(next_value(arg).c_str());
		} else if (arg == "--clip-dir") {
			ctx.clip_dir = fs::absolute(next_value(arg)).string();
		} else if (arg == "--clipseg-dir") {
			ctx.clipseg_dir = fs::absolute(next_value(arg)).string();
		} else if (arg == "--web-root") {
			ctx.web_root = fs::absolute(next_value(arg)).string();
		} else if (arg == "--job-root") {
			ctx.job_root = fs::absolute(next_value(arg)).string();
		} else if (arg == "--config-file") {
			ctx.config_path = fs::absolute(next_value(arg)).string();
		} else if (arg == "--help" || arg == "-h") {
			print_usage(argv[0]);
			return 0;
		} else {
			std::cerr << "Unknown option: " << arg << "\n";
			print_usage(argv[0]);
			return 1;
		}
	}

	if (!dir_exists(ctx.web_root)) {
		std::cerr << "Web root does not exist: " << ctx.web_root << "\n";
		return 1;
	}
	if (!ensure_directory(ctx.job_root)) {
		std::cerr << "Unable to create job root: " << ctx.job_root << "\n";
		return 1;
	}
	{
		std::error_code ec;
		fs::create_directories(fs::path(ctx.config_path).parent_path(), ec);
	}
	if (!load_saved_config(ctx)) {
		std::cerr << "Unable to load config file: " << ctx.config_path << "\n";
		return 1;
	}

	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd < 0) {
		std::perror("socket");
		return 1;
	}

	int reuse = 1;
	setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

	sockaddr_in addr {};
	addr.sin_family = AF_INET;
	addr.sin_port = htons(static_cast<uint16_t>(ctx.port));
	if (inet_pton(AF_INET, ctx.bind_host.c_str(), &addr.sin_addr) != 1) {
		std::cerr << "Invalid bind host: " << ctx.bind_host << "\n";
		close(server_fd);
		return 1;
	}

	if (bind(server_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
		std::perror("bind");
		close(server_fd);
		return 1;
	}

	if (listen(server_fd, kListenBacklog) < 0) {
		std::perror("listen");
		close(server_fd);
		return 1;
	}

	ctx.server_fd = server_fd;
	g_server_ctx = &ctx;
	std::signal(SIGINT, signal_handler);
	std::signal(SIGTERM, signal_handler);
	std::signal(SIGPIPE, SIG_IGN);

	std::cout << "clip_web_portal listening on http://" << ctx.bind_host << ":" << ctx.port << "\n";
	std::cout << "clip_dir=" << ctx.clip_dir << "\n";
	std::cout << "clipseg_dir=" << ctx.clipseg_dir << "\n";
	std::cout << "web_root=" << ctx.web_root << "\n";
	std::cout << "job_root=" << ctx.job_root << "\n";
	std::cout << "config_path=" << ctx.config_path << "\n";

	while (!ctx.stop.load()) {
		sockaddr_in client_addr {};
		socklen_t client_len = sizeof(client_addr);
		int client_fd = accept(server_fd, reinterpret_cast<sockaddr *>(&client_addr), &client_len);
		if (client_fd < 0) {
			if (ctx.stop.load()) {
				break;
			}
			if (errno == EINTR) {
				continue;
			}
			std::perror("accept");
			continue;
		}
		std::thread([&ctx, client_fd]() {
			handle_client(ctx, client_fd);
		}).detach();
	}

	if (ctx.server_fd >= 0) {
		close(ctx.server_fd);
		ctx.server_fd = -1;
	}

	return 0;
}
