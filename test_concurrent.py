#!/usr/bin/env python3
"""
Concurrent client test for HTTP server
Tests multiple simultaneous connections to verify epoll functionality
"""

import requests
import threading
import time
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed

HOST = "127.0.0.1"
PORT = "8080"
URL = f"http://{HOST}:{PORT}/index.html"
NUM_CLIENTS = 50
MAX_WORKERS = None  # None = no limit, use all requested workers (for true concurrent test)

def make_request(client_id):
    """Make a single HTTP request and return result"""
    try:
        start_time = time.time()
        response = requests.get(URL, timeout=60)  # Increased timeout for high load
        end_time = time.time()
        duration = end_time - start_time
        
        if response.status_code == 200:
            return {
                'id': client_id,
                'status': 'SUCCESS',
                'http_code': response.status_code,
                'duration': duration,
                'size': len(response.content)
            }
        else:
            return {
                'id': client_id,
                'status': 'FAILED',
                'http_code': response.status_code,
                'duration': duration,
                'size': 0
            }
    except Exception as e:
        return {
            'id': client_id,
            'status': 'ERROR',
            'http_code': 0,
            'duration': 0,
            'error': str(e)
        }

def test_concurrent(num_clients):
    """Test with specified number of concurrent clients"""
    print("=" * 50)
    print(f"Concurrent Client Test - {num_clients} clients")
    print("=" * 50)
    print(f"Server: {HOST}:{PORT}")
    print(f"URL: {URL}")
    print("")
    
    # Check if server is running
    try:
        test_response = requests.get(URL, timeout=2)
        if test_response.status_code != 200:
            print(f"WARNING: Server returned HTTP {test_response.status_code}")
    except requests.exceptions.RequestException as e:
        print(f"ERROR: Cannot connect to server: {e}")
        print(f"Please start the server first:")
        print(f"  ./httpd --ip {HOST} --port {PORT} --root_dir ./tests/test_root_dir/ --server_name \"Capsule\"")
        return
    
    print("Server is running. Starting concurrent test...")
    
    # Launch all requests concurrently
    # For true concurrent test, use all workers requested
    if MAX_WORKERS is None:
        max_workers = num_clients  # No limit - all requests truly concurrent
        print(f"Launching {num_clients} truly concurrent connections (all at once)...")
    else:
        max_workers = min(num_clients, MAX_WORKERS)
        if num_clients > MAX_WORKERS:
            print(f"Note: Using {max_workers} concurrent workers (limited to avoid system overload)")
            print(f"      {num_clients} total requests will be queued and processed in batches")
    print("")
    
    print("Starting timer... All requests launched simultaneously!")
    start_time = time.time()
    results = []
    
    # Launch ALL requests at once (truly concurrent)
    with ThreadPoolExecutor(max_workers=max_workers) as executor:
        # Submit all futures immediately - they all start at the same time
        futures = [executor.submit(make_request, i) for i in range(1, num_clients + 1)]
        
        completed = 0
        for future in as_completed(futures):
            result = future.result()
            results.append(result)
            completed += 1
            
            # Show progress for large tests
            if num_clients > 100:
                if completed % 100 == 0 or completed == num_clients:
                    successful_so_far = sum(1 for r in results if r['status'] == 'SUCCESS')
                    print(f"Progress: {completed}/{num_clients} ({successful_so_far} successful)")
            else:
                # Show all results for small tests
                if result['status'] == 'SUCCESS':
                    print(f"Client {result['id']:3d}: {result['status']:8s} (HTTP {result['http_code']}, {result['duration']:.3f}s, {result['size']} bytes)")
                elif result['status'] == 'FAILED':
                    print(f"Client {result['id']:3d}: {result['status']:8s} (HTTP {result['http_code']}, {result['duration']:.3f}s)")
                else:
                    print(f"Client {result['id']:3d}: {result['status']:8s} - {result.get('error', 'Unknown error')}")
    
    end_time = time.time()
    total_time = end_time - start_time
    
    # Statistics
    successful = sum(1 for r in results if r['status'] == 'SUCCESS')
    failed = sum(1 for r in results if r['status'] == 'FAILED')
    errors = sum(1 for r in results if r['status'] == 'ERROR')
    
    avg_duration = sum(r['duration'] for r in results if r['duration'] > 0) / len([r for r in results if r['duration'] > 0]) if results else 0
    
    print("")
    print("=" * 50)
    print("Test Results")
    print("=" * 50)
    print(f"Total clients:     {num_clients}")
    print(f"Successful:        {successful}")
    print(f"Failed:            {failed}")
    print(f"Errors:            {errors}")
    print(f"Total time:        {total_time:.3f}s")
    print(f"Average per req:   {avg_duration:.3f}s")
    print(f"Requests/sec:      {num_clients / total_time:.2f}")
    print("=" * 50)

if __name__ == "__main__":
    num_clients = int(sys.argv[1]) if len(sys.argv) > 1 else NUM_CLIENTS
    test_concurrent(num_clients)

