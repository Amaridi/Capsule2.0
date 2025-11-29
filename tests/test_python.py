import subprocess as sp
import time
import http
import socket
import pytest
import requests
import os
import stat

HOST = "127.0.0.1"
PORT = "8080"

EXECUTABLE = "./httpd"

def spawn_httpd(stdout_filename,args=[]):
    with open(stdout_filename, "w" ) as f:
        httpd_proc = sp.Popen([EXECUTABLE,"--pid_file","/tmp/HTTPd.pid","--port",PORT,"--ip",HOST,"--root_dir","./test_root_dir/","--server_name","httpd"] if args == [] else [EXECUTABLE] + args,stdout=f,stderr=sp.PIPE,bufsize=0)
        time.sleep(0.2)
        return httpd_proc

def kill_httpd(proc):
    proc.kill()

def test_bad_config():
    proc = spawn_httpd("out.log",["--amar","idinarene"])
    proc.wait(1)
    try:
        assert proc.returncode == 2
    finally:
        kill_httpd(proc)


# 1 - Test basic
def test_get_index():
    proc = spawn_httpd("out.log")
    req = requests.get(f"http://{HOST}:{PORT}/index.html")
    assert req.status_code == 200
    with open("./test_root_dir/index.html","r") as f:
        try:
            assert f.read() == req.text
        finally:
            kill_httpd(proc)

# 2 - Test avec le default-test
def test_get_default():
    proc = spawn_httpd("out.log")
    req = requests.get(f"http://{HOST}:{PORT}/")
    assert req.status_code == 200
    with open("./test_root_dir/index.html","r") as f:
        try:
            assert f.read() == req.text
        finally:
            kill_httpd(proc)
# 3 - Test avec un file qui exite pas
def test_no_file():
    proc = spawn_httpd("out.log")
    req = requests.get(f"http://{HOST}:{PORT}/notindex.html")
    assert req.status_code == 404


# 4 - Test avec le code (400)
def test_bad_request():
    proc= spawn_httpd("out.log")

    sock = socket.socket(socket.AF_INET,socket.SOCK_STREAM)
    sock.connect((HOST,int(PORT)))

    request = f"GET /index.html /FTP/1.1\r\nHOST: {HOST}:{PORT}\r\nConnection close\r\n\r\n"
    sock.sendall(request.encode())

    resp = sock.recv(1024)
    resp_decoded = resp.decode()

    try:
        assert "400 Bad Request" in resp_decoded
    finally:
        kill_httpd(proc)

# 5 - Test la method Head
def test_head_method():
    proc = spawn_httpd("out.log")
    try:
        req = requests.head(f"http://{HOST}:{PORT}/index.html")
        assert req.status_code == 200
        assert req.text == ""
        with open("./test_root_dir/index.html", "rb") as f:
            expected_len = len(f.read())
        
        assert "Content-Length" in req.headers
        assert int(req.headers["Content-Length"]) == expected_len
        
    finally:
        kill_httpd(proc)


# 6 - (405 Method Not Allowed)
def test_method_not_allowed():
    proc = spawn_httpd("out.log")
    try:
        req = requests.post(f"http://{HOST}:{PORT}/index.html", data={"key": "value"})
        assert req.status_code == 405
        req = requests.delete(f"http://{HOST}:{PORT}/index.html")
        assert req.status_code == 405
    finally:
        kill_httpd(proc)

# 7 - (505)
def test_wrong_http_version():
    proc = spawn_httpd("out.log")
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.connect((HOST, int(PORT)))
        request = f"GET /index.html HTTP/1.0\r\nHost: {HOST}:{PORT}\r\n\r\n"
        sock.sendall(request.encode())
        
        resp = sock.recv(1024).decode()
        
        assert "505" in resp or "Version Not Supported" in resp
    finally:
        sock.close()
        kill_httpd(proc)

# 8 - (400 Bad Request)
def test_missing_host_header():
    proc = spawn_httpd("out.log")
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.connect((HOST, int(PORT)))
        request = "GET /index.html HTTP/1.1\r\nConnection: close\r\n\r\n"
        sock.sendall(request.encode())
        
        resp = sock.recv(1024).decode()
        
        assert "400 Bad Request" in resp
    finally:
        sock.close()
        kill_httpd(proc)

# 9 - (403 Forbidden)
def test_forbidden_file():
    secret_file = "./test_root_dir/secret.html"
    with open(secret_file, "w") as f:
        f.write("Top Secret")
    
    os.chmod(secret_file, 0o000)
    
    proc = spawn_httpd("out.log")
    try:
        req = requests.get(f"http://{HOST}:{PORT}/secret.html")
        assert req.status_code == 403
    finally:
        os.chmod(secret_file, 0o644)
        os.remove(secret_file)
        kill_httpd(proc)

# 10. Test Case Insensitive
def test_header_case_insensitivity():
    proc = spawn_httpd("out.log")
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        sock.connect((HOST, int(PORT)))
        
        request = f"GET /index.html HTTP/1.1\r\nhOsT: {HOST}:{PORT}\r\nConnection: close\r\n\r\n"
        sock.sendall(request.encode())
        
        resp = sock.recv(1024).decode()
        
        assert "200 OK" in resp
    finally:
        sock.close()
        kill_httpd(proc)

# 11. Test Connection Close
def test_connection_close():
    proc = spawn_httpd("out.log")
    try:
        req = requests.get(f"http://{HOST}:{PORT}/index.html")
        assert req.status_code == 200
        assert "close" in req.headers.get("Connection", "").lower()
    finally:
        kill_httpd(proc)
