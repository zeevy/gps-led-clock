/**
 * @file WebOrigin.h
 * @brief Which requests the web UI answers on the home network (tested on the PC)
 *
 * Another web page open in the house must not use the clock. Two checks stop it:
 *
 * - Host: the browser sends the name it used. The clock answers only its address or
 *   its own name, so a page that points its own name at the clock (DNS rebinding)
 *   gets nothing. The own name may end in the router's domain, as gps-clock-1a2b.lan,
 *   since many routers add one. Another page would have to guess the 4 hex digits.
 * - Origin: a browser names the page that sent a POST or opens a WebSocket. Only the
 *   clock's own page may, so another page cannot post wrong PINs to lock the PIN, or
 *   watch the live view. Tools such as curl send no Origin, and they still work.
 *
 * @license MIT
 */

#ifndef WEB_ORIGIN_H
#define WEB_ORIGIN_H

/**
 * @brief true for a Host the clock answers: an IPv4 address, an IPv6 address in [ ],
 * or its own name alone or with a domain after a dot (.local, .lan), each with or
 * without a port. The name is compared without case.
 * @param ownName the clock's name on the network, "gps-clock-1a2b"
 */
bool webHostAllowed(const char* host, const char* ownName);

/**
 * @brief true when the Origin header comes from the clock's own page: none at all, or
 * "http://" and the same Host. "null" and every other page are refused.
 * @param origin nullptr or "" when the request has none
 */
bool webOriginAllowed(const char* origin, const char* host);

#endif // WEB_ORIGIN_H
