package cc.arduino.ai;

import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.URI;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.concurrent.TimeUnit;

import cc.arduino.Constants;
import processing.app.PreferencesData;

/**
 * The quick look before a message whether the AI service can be reached at
 * all (the network up, the server running), so a message does not wait for
 * Hermes' retries (minutes) when it cannot. Only a connection is made, nothing
 * is sent: no TLS either (a company's own certificate would fail Java's check
 * but work for Hermes).
 */
final class ServerCheck {

  /** How long a connection may take before the service counts as not reachable. */
  static final int CONNECT_MS = 3000;

  /** Where Hermes sends each cloud service's requests (the same hosts as the model lists). */
  private static final Map<String, String> CLOUD = new HashMap<>();

  static {
    CLOUD.put("openai-api", "https://api.openai.com");
    CLOUD.put("anthropic", "https://api.anthropic.com");
    CLOUD.put("gemini", "https://generativelanguage.googleapis.com");
    CLOUD.put("openrouter", "https://openrouter.ai");
    CLOUD.put("deepseek", "https://api.deepseek.com");
  }

  private ServerCheck() {
  }

  /** The address the chat's requests go to: the Base URL of a Custom server, a cloud service's own; or null. */
  static String address(AiSettings s) {
    if (s.getProvider().needsBaseUrl) {
      return s.baseUrl == null || s.baseUrl.trim().isEmpty() ? null : s.baseUrl.trim();
    }
    return CLOUD.get(s.getProvider().id);
  }

  /** The host of an address (e.g. api.openai.com), for messages. */
  static String host(String address) {
    try {
      String h = new URI(address.trim()).getHost();
      return h == null ? address : h;
    } catch (Exception e) {
      return address;
    }
  }

  /**
   * A connection to this address can be made within about 3 seconds: to the
   * server itself, or to the proxy Hermes would go through. False without a
   * network, for a server that does not run, or a host that is not found.
   */
  static boolean reachable(String address) {
    String host;
    int port;
    try {
      URI uri = new URI(address.trim());
      host = uri.getHost();
      port = uri.getPort() > 0 ? uri.getPort() : "http".equalsIgnoreCase(uri.getScheme()) ? 80 : 443;
    } catch (Exception e) {
      return false;
    }
    if (host == null) {
      return false;
    }
    if (!nearby(host)) {
      HostPort proxy = proxy();
      if (proxy != null) {
        return connects(proxy.host, proxy.port);
      }
    }
    return connects(host, port);
  }

  private static boolean connects(String host, int port) {
    try (Socket socket = new Socket(java.net.Proxy.NO_PROXY)) {
      socket.connect(new InetSocketAddress(host, port), CONNECT_MS);
      return true;
    } catch (Exception e) {
      return false; // no network, refused, timed out, host not found
    }
  }

  /** A host Hermes reaches without a proxy: this computer or the local network (by address, or a name without dots). */
  static boolean nearby(String host) {
    String h = host.toLowerCase(Locale.ROOT);
    if (h.startsWith("[")) {
      h = h.substring(1, h.length() - 1);
    }
    if (h.equals("localhost") || !h.contains(".") && !h.contains(":")) {
      return true;
    }
    if (!h.matches("[0-9.]+") && !h.contains(":")) {
      return false; // a name: not looked up here (no network: no answer)
    }
    try {
      InetAddress a = InetAddress.getByName(h); // a literal address: no lookup
      return a.isLoopbackAddress() || a.isSiteLocalAddress() || a.isLinkLocalAddress();
    } catch (Exception e) {
      return false;
    }
  }

  static final class HostPort {
    final String host;
    final int port;

    HostPort(String host, int port) {
      this.host = host;
      this.port = port;
    }

    @Override
    public String toString() {
      return host + ":" + port;
    }
  }

  /**
   * The proxy Hermes goes through, in the order it is found: the one set in
   * Preferences &gt; Network (passed to Hermes), the environment's, Windows'
   * own (Internet Options; Python reads it from the registry). Null: direct.
   */
  static HostPort proxy() {
    if (Constants.PROXY_TYPE_MANUAL.equals(PreferencesData.get(Constants.PREF_PROXY_TYPE))) {
      String host = PreferencesData.get(Constants.PREF_PROXY_MANUAL_HOSTNAME, "").trim();
      if (!host.isEmpty()) {
        boolean socks = "SOCKS".equalsIgnoreCase(PreferencesData.get(Constants.PREF_PROXY_MANUAL_TYPE, ""));
        return new HostPort(host, port(PreferencesData.get(Constants.PREF_PROXY_MANUAL_PORT, "").trim(), socks ? 1080 : 80));
      }
    }
    for (String name : new String[]{"HTTPS_PROXY", "https_proxy", "ALL_PROXY", "all_proxy", "HTTP_PROXY", "http_proxy"}) {
      HostPort p = parse(System.getenv(name));
      if (p != null) {
        return p;
      }
    }
    return processing.app.helpers.OSUtils.isWindows() ? windowsProxy() : null;
  }

  /** "http://user:pass@host:port", "socks5://host:port" or "host:port". */
  static HostPort parse(String proxy) {
    if (proxy == null || proxy.trim().isEmpty()) {
      return null;
    }
    String p = proxy.trim();
    if (!p.contains("://")) {
      p = "http://" + p;
    }
    try {
      URI uri = new URI(p);
      if (uri.getHost() == null) {
        return null;
      }
      boolean socks = uri.getScheme().toLowerCase(Locale.ROOT).startsWith("socks");
      return new HostPort(uri.getHost(), uri.getPort() > 0 ? uri.getPort() : socks ? 1080 : 80);
    } catch (Exception e) {
      return null;
    }
  }

  private static int port(String s, int otherwise) {
    try {
      return Integer.parseInt(s);
    } catch (NumberFormatException e) {
      return otherwise;
    }
  }

  /** Internet Options' proxy (ProxyEnable / ProxyServer), as Python's urllib reads it. */
  private static HostPort windowsProxy() {
    try {
      Process p = new ProcessBuilder("reg", "query", "HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings")
          .redirectErrorStream(true).start();
      p.getOutputStream().close();
      boolean enabled = false;
      String server = null;
      try (BufferedReader in = new BufferedReader(new InputStreamReader(p.getInputStream(), StandardCharsets.UTF_8))) {
        for (String line; (line = in.readLine()) != null; ) {
          String[] f = line.trim().split("\\s+", 3);
          if (f.length == 3 && f[0].equalsIgnoreCase("ProxyEnable")) {
            enabled = !f[2].trim().equalsIgnoreCase("0x0");
          } else if (f.length == 3 && f[0].equalsIgnoreCase("ProxyServer")) {
            server = f[2].trim();
          }
        }
      }
      p.waitFor(2, TimeUnit.SECONDS);
      if (!enabled || server == null) {
        return null;
      }
      // "host:port", or per scheme: "http=host:port;https=host:port"
      if (server.contains("=")) {
        String any = null;
        for (String part : server.split(";")) {
          String[] kv = part.split("=", 2);
          if (kv.length == 2) {
            if (kv[0].trim().equalsIgnoreCase("https")) {
              return parse(kv[1]);
            }
            if (any == null) {
              any = kv[1];
            }
          }
        }
        return parse(any);
      }
      return parse(server);
    } catch (Exception e) {
      return null;
    }
  }
}
