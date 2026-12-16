nm.addQueryHeader("User-Agent", "Mozilla/5.0");
if (nm.doGet("https://example.com/")) {
    print(nm.responseHeaderByName("Content-Type"));
}
