#include <iostream>
#include <cstdlib>
#include <string>
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <thread>
#include <fstream>
#include <vector>
#include <zlib.h>

std::string compress_gzip(const std::string &data)
{
  z_stream zs;
  memset(&zs, 0, sizeof(zs));

  if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 | 16, 8, Z_DEFAULT_STRATEGY) != Z_OK)
  {
    throw std::runtime_error("deflateInit2 failed");
  }

  zs.next_in = (Bytef *)data.data();
  zs.avail_in = data.size();

  int ret;
  char outbuffer[32768];
  std::string outstring;

  // Retrieve the compressed bytes blockwise
  do
  {
    zs.next_out = reinterpret_cast<Bytef *>(outbuffer);
    zs.avail_out = sizeof(outbuffer);

    ret = deflate(&zs, Z_FINISH);

    if (outstring.size() < zs.total_out)
    {
      outstring.append(outbuffer, zs.total_out - outstring.size());
    }
  } while (ret == Z_OK);

  deflateEnd(&zs);

  if (ret != Z_STREAM_END)
  {
    throw std::runtime_error("Exception during zlib compression");
  }

  return outstring;
}

void handleClient(int client_fd, std::string directory)
{

  // Buffer to store data
  char buffer[1024];

  while (true)
  {
    // Read request into buffer
    size_t bytes_read = recv(client_fd, buffer, sizeof(buffer), 0);
    if (bytes_read <= 0) break; // Connection closed

    // Parse the parts of request then get path
    std::string request(buffer, bytes_read);
    size_t first_space = request.find(' ');
    size_t second_space = request.find(' ', first_space + 1);
    std::string path = request.substr(first_space + 1, second_space - first_space - 1);
    std::string method = request.substr(0, first_space); // HTTP Method

    bool shouldClose = request.find("Connection: close") != std::string::npos;
    std::string connectionHeader = shouldClose ? "Connection: close\r\n" : "";

    // Respond OK
    if (path == "/")
    {
      std::string responseOK = "HTTP/1.1 200 OK\r\n" + connectionHeader + "\r\n";
      send(client_fd, responseOK.c_str(), responseOK.length(), 0);
    }
    // If path contain /echo/
    else if (path.rfind("/echo/", 0) == 0)
    {
      // Check if gzip is in the request header
      if (request.find("gzip") != std::string::npos)
      {
        // Get string after /echo/
        std::string echoStr = path.substr(6);
        std::string compressed = compress_gzip(echoStr);
        std::string echoResponse = "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Type: text/plain\r\nContent-Length: " 
        + std::to_string(compressed.size()) + "\r\n" + connectionHeader + "\r\n";

        // Header send
        send(client_fd, echoResponse.c_str(), echoResponse.length(), 0);

        // Body send
        send(client_fd, compressed.c_str(), compressed.size(), 0);
      }
      // Normal response
      else
      {
        // Get string after /echo/
        std::string echoStr = path.substr(6);
        std::string echoResponse = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: " 
        + std::to_string(echoStr.length()) + "\r\n" + connectionHeader + "\r\n" + echoStr;
        send(client_fd, echoResponse.c_str(), echoResponse.length(), 0);
      }
    }
    else if (path.rfind("/user-agent", 0) == 0)
    {
      // Extract user-agent
      size_t agentFirst_space = request.find("User-Agent: ");
      size_t agentSecond_space = request.find("\r\n", agentFirst_space + 1);
      std::string agentPath = request.substr(agentFirst_space + 12, agentSecond_space - (agentFirst_space + 12));
      std::string userAgentResponse = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: " 
      + std::to_string((int)agentPath.length()) + "\r\n" + connectionHeader + "\r\n" + agentPath;
      send(client_fd, userAgentResponse.c_str(), userAgentResponse.length(), 0);
    }
    else if (path.rfind("/files/", 0) == 0)
    {
      if (method == "GET")
      {
        // Extract files
        std::string filesString = path.substr(7);

        std::ifstream file(directory + filesString, std::ios::binary);
        if (!file.is_open())
        {
          std::string responseERR = "HTTP/1.1 404 Not Found\r\n" + connectionHeader + "\r\n";
          send(client_fd, responseERR.c_str(), responseERR.length(), 0);
        }
        else
        {
          file.seekg(0, std::ios::end);        // Move to end first
          std::streamsize size = file.tellg(); // Get current pointer position
          file.seekg(0, std::ios::beg);        // Move pointer to the beginning
          std::vector<char> buff(size);        // Read the content
          file.read(buff.data(), size);

          std::string headers = "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: " 
          + std::to_string(size) + "\r\n" + connectionHeader + "\r\n";

          // First send headers
          send(client_fd, headers.c_str(), headers.length(), 0);

          // Then send file contents
          send(client_fd, buff.data(), size, 0);
        }
      }
      else if (method == "POST")
      {
        // Extract the body from the request
        size_t bodyStart = request.find("\r\n\r\n") + 4;
        std::string body = request.substr(bodyStart);

        // Extract files
        std::string filesString = path.substr(7);

        // Open the file
        std::ofstream file(directory + filesString, std::ios::binary);
        if (!file.is_open())
        {
          std::string responseERR = "HTTP/1.1 404 Not Found\r\n" + connectionHeader + "\r\n";
          send(client_fd, responseERR.c_str(), responseERR.length(), 0);
        }
        else
        {
          file.write(body.c_str(), body.length()); // Write contents of body to file
          file.close();

          // Created message response
          std::string responseCreated = "HTTP/1.1 201 Created\r\n" + connectionHeader + "\r\n";
          send(client_fd, responseCreated.c_str(), responseCreated.length(), 0);
        }
      }
    }
    // Respond Error
    else
    {
      std::string responseERR = "HTTP/1.1 404 Not Found\r\n" + connectionHeader + "\r\n";
      send(client_fd, responseERR.c_str(), responseERR.length(), 0);
    }
    
    if (shouldClose) break;
  }

  close(client_fd);
}

int main(int argc, char **argv)
{
  // Flush after every std::cout / std::cerr
  std::cout << std::unitbuf;
  std::cerr << std::unitbuf;

  std::cout << "Logs from your program will appear here!\n";

  // Get directory
  std::string directory = "";
  if (argc > 2)
    directory = argv[2];

  // Create socket
  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd < 0)
  {
    std::cerr << "Failed to create server socket\n";
    return 1;
  }

  // Since the tester restarts your program quite often, setting SO_REUSEADDR
  // ensures that we don't run into 'Address already in use' errors
  int reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
  {
    std::cerr << "setsockopt failed\n";
    return 1;
  }

  // Bind to port 4221
  struct sockaddr_in server_addr;
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = INADDR_ANY;
  server_addr.sin_port = htons(4221);

  if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) != 0)
  {
    std::cerr << "Failed to bind to port 4221\n";
    return 1;
  }

  // Listen for connections up to 5 pending connections can queue
  int connection_backlog = 5;
  if (listen(server_fd, connection_backlog) != 0)
  {
    std::cerr << "listen failed\n";
    return 1;
  }

  // Loop to accept and handle concurrent connections
  while (true)
  {
    // Accept a connection
    struct sockaddr_in client_addr;
    int client_addr_len = sizeof(client_addr);

    std::cout << "Waiting for a client to connect...\n";

    int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, (socklen_t *)&client_addr_len);
    std::cout << "Client connected\n";

    std::thread t(handleClient, client_fd, directory);

    t.detach();
  }
  // Close server socket
  close(server_fd);

  return 0;
}
