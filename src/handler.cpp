#include "handler.hpp"
#include "compress.hpp"
#include <cstring>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <fstream>
#include <vector>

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
      size_t pos = request.find("User-Agent: ");
      size_t end = request.find("\r\n", pos + 1);
      std::string agentPath = request.substr(pos + 12, end - (pos + 12));
      std::string userAgentResponse = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: "
      + std::to_string(agentPath.length()) + "\r\n" + connectionHeader + "\r\n" + agentPath;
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
