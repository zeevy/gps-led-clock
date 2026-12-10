// Unit tests for the Host and Origin checks in lib/WifiLogic/WebOrigin: which requests
// the web UI answers on the home network. They run on the PC: pio test -e native

#include <unity.h>

#include "WebOrigin.h"

void setUp() {}
void tearDown() {}

static const char* const NAME = "gps-clock-1a2b";

static void test_host_takes_an_address_or_the_own_name() {
  TEST_ASSERT_TRUE(webHostAllowed("192.168.1.23", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("192.168.1.23:80", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("10.0.0.255", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("gps-clock-1a2b", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("gps-clock-1a2b.local", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("GPS-Clock-1A2B.Local:8080", NAME));  // names have no case
  TEST_ASSERT_TRUE(webHostAllowed("gps-clock-1a2b.lan", NAME));          // the router's own domain
  TEST_ASSERT_TRUE(webHostAllowed("gps-clock-1a2b.fritz.box", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("[fe80::1a2b:3cff:fe4d:5e6f]", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("[fe80::1]:80", NAME));
  TEST_ASSERT_TRUE(webHostAllowed("[fe80::1%25en0]", NAME));
}

static void test_host_refuses_other_names() {
  TEST_ASSERT_FALSE(webHostAllowed("evil.example", NAME));       // a name pointed at the clock
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2bx", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2bx.lan", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("x.gps-clock-1a2b.lan", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2b.", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2b.lan.", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2b.l_n", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-1a2", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("gps-clock-9999.local", NAME));  // another clock's name
  TEST_ASSERT_FALSE(webHostAllowed("localhost", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("", NAME));
  TEST_ASSERT_FALSE(webHostAllowed(nullptr, NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.23", ""));
}

static void test_host_refuses_almost_addresses() {
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.256", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.23.", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.2.3", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168..23", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("1921.168.1.23", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.23:", NAME));       // a colon with no port
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.23:8o", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("192.168.1.23.nip.io", NAME));  // a public name for an address
  TEST_ASSERT_FALSE(webHostAllowed("[evil.example]", NAME));
  TEST_ASSERT_FALSE(webHostAllowed("[]", NAME));
}

static void test_origin_must_be_the_clock_page() {
  TEST_ASSERT_TRUE(webOriginAllowed(nullptr, "192.168.1.23"));  // curl and other tools send none
  TEST_ASSERT_TRUE(webOriginAllowed("", "192.168.1.23"));
  TEST_ASSERT_TRUE(webOriginAllowed("http://192.168.1.23", "192.168.1.23"));
  TEST_ASSERT_TRUE(webOriginAllowed("http://gps-clock-1a2b.local", "GPS-CLOCK-1A2B.local"));
  TEST_ASSERT_TRUE(webOriginAllowed("http://192.168.1.23:8080", "192.168.1.23:8080"));
  TEST_ASSERT_FALSE(webOriginAllowed("http://evil.example", "192.168.1.23"));
  TEST_ASSERT_FALSE(webOriginAllowed("http://localhost:5173", "gps-clock-1a2b.local"));
  TEST_ASSERT_FALSE(webOriginAllowed("https://192.168.1.23", "192.168.1.23"));
  TEST_ASSERT_FALSE(webOriginAllowed("http://192.168.1.23:8080", "192.168.1.23"));
  TEST_ASSERT_FALSE(webOriginAllowed("http://192.168.1.2", "192.168.1.23"));
  TEST_ASSERT_FALSE(webOriginAllowed("null", "192.168.1.23"));  // a sandboxed page or a file
  TEST_ASSERT_FALSE(webOriginAllowed("http://192.168.1.23", nullptr));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_host_takes_an_address_or_the_own_name);
  RUN_TEST(test_host_refuses_other_names);
  RUN_TEST(test_host_refuses_almost_addresses);
  RUN_TEST(test_origin_must_be_the_clock_page);
  return UNITY_END();
}
