if (nm.doGet("https://example.com/image.png") && nm.responseCode() == 200) {
    if (!PutFileContents("image.png", nm.responseBody())) {
        WriteLog("error", "Could not save image.png");
    }
}
