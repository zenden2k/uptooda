if (nm.doGet("https://example.com/search?q=" + nm.urlEncode("example")) && nm.responseCode() == 200) {
    print(nm.responseBody());
}
