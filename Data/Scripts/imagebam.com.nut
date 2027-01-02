const BASE_URL = "https://imagebam.com/";

function UploadFile(FileName, options) {
    local name = options.getTask().getFileTask().getDisplayName();
    local mime = GetFileMimeType(FileName);

    if (!nm.doGet(BASE_URL) || nm.responseCode() != 200) {
        WriteLog("error", "[imagebam.com] Cannot load upload form (HTTP " + nm.responseCode() + ")");
        return ResultCode.Failure;
    }

    local doc = Document(nm.responseBody());
    local node = doc.find("meta[name=csrf-token]");
    if (!node.length() || node.attr("content") == "") {
        WriteLog("error", "[imagebam.com] Cannot find CSRF token");
        return ResultCode.Failure;
    }
    local csrfToken = node.attr("content");

    nm.setUrl(BASE_URL + "upload/session");
    nm.setReferer(BASE_URL);
    nm.addQueryHeader("X-Requested-With", "XMLHttpRequest");
    nm.addQueryHeader("X-CSRF-TOKEN", csrfToken);
    nm.addPostField("thumbnail_size", "2");
    nm.addPostField("content_type", "sfw");
    nm.addPostField("comments_enabled", "false");

    if (!nm.doPost("") || nm.responseCode() != 200) {
        WriteLog("error", "[imagebam.com] Cannot create upload session (HTTP " + nm.responseCode() + ")");
        return ResultCode.Failure;
    }

    local session = ParseJSON(nm.responseBody());
    if (typeof session != "table" || !("data" in session) || typeof session.data != "string" || session.data == "" ||
        !("session" in session) || typeof session.session != "string" || session.session == "") {
        WriteLog("error", "[imagebam.com] Invalid upload session response");
        return ResultCode.Failure;
    }

    nm.setUrl(BASE_URL + "upload");
    nm.addQueryHeader("X-Requested-With", "XMLHttpRequest");
    nm.setReferer(BASE_URL);
    nm.addPostField("data", session.data);
    nm.addPostField("_token", csrfToken);
    nm.addPostFieldFile("files[0]", FileName, name, mime);
    if (!nm.doUploadMultipartData() || nm.responseCode() != 200) {
        WriteLog("error", "[imagebam.com] Upload failed (HTTP " + nm.responseCode() + ")");
        return ResultCode.Failure;
    }

    local upload = ParseJSON(nm.responseBody());
    if (typeof upload != "table" || !("success" in upload) || !upload.success) {
        WriteLog("error", "[imagebam.com] Server did not confirm the upload");
        return ResultCode.Failure;
    }

    local resultUrl = BASE_URL + "upload/complete?session=" + nm.urlEncode(session.session);
    if (!nm.doGet(resultUrl) || nm.responseCode() != 200) {
        WriteLog("error", "[imagebam.com] Cannot load upload results (HTTP " + nm.responseCode() + ")");
        return ResultCode.Failure;
    }

    local results = nm.responseBody();
    local view = CRegExp(@"(https://(?:www\.)?imagebam\.com/view/[a-z0-9]+)", "i");
    if (!view.match(results)) {
        WriteLog("error", "[imagebam.com] No image link in upload results");
        return ResultCode.Failure;
    }

    local viewUrl = view.getMatch(1);
    options.setViewUrl(viewUrl);
    local thumb = CRegExp(@"\[IMG\](.+?)\[/IMG\]", "i");
    if (thumb.match(results)) {
        options.setThumbUrl(thumb.getMatch(1));
    }
    local removal = CRegExp(@"(https://(?:www\.)?imagebam\.com/[a-z0-9]+/delete/[a-z0-9]+)", "i");
    if (removal.match(results)) {
        options.setDeleteUrl(removal.getMatch(1));
    }

    // ImageBam sets this cookie on the SFW interstitial before showing the full image.
    nm.addQueryHeader("Cookie", "sfw_inter=1");
    if (nm.doGet(viewUrl) && nm.responseCode() == 200) {
        doc = Document(nm.responseBody());
        node = doc.find(".main-image");
        if (node.length()) {
            options.setDirectUrl(node.attr("src"));
        }
    }
    return ResultCode.Success;
}
