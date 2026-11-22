#include <gtest/gtest.h>

class RTSPTest : public testing::Test
{
  protected:
    RTSPTest();
    ~RTSPTest();

    int get_fd() const;

    int receive(char *buffer, size_t buffer_size);

    std::string make_request(const char *message, size_t message_length);

    std::string get_session_id(const std::string &response);
    std::string build_control_message(const std::string &response, const char *message_fmt, size_t message_fmt_size);

    int bind_udp_socket(short port);
    std::string receive_udp(int fd);

  private:
    int fd = 0, child_pid = 0;

    void start_server();
};
