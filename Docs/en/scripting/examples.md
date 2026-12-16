# Squirrel examples

These example scripts demonstrate request construction, response parsing, and callbacks. Adapt the service addresses and parameters to the API of your host.

## Hosting and authentication

- [Complete hosting plugin](examples/example.nut)
- [OAuth 2.0 authorization](examples/oauth.nut)
- [Upload filter](examples/uploadfilter.nut)

## HTTP and FTP

- [GET request](examples/networkclient_get.nut)
- [Download to a file](examples/networkclient_get_file.nut)
- [Read response headers](examples/networkclient_header.nut)
- [Submit a form](examples/networkclient_post.nut)
- [Send a raw POST body](examples/networkclient_post_raw.nut)
- [Send a PUT request](examples/networkclient_put.nut)
- [Multipart file upload](examples/networkclient_upload.nut)
- [FTP upload](examples/networkclient_ftp.nut)

## Parsing

- [Parse JSON](examples/parse_json.nut)
- [Parse XML](examples/parse_xml.nut)
- [Iterate over XML child nodes](examples/xml_each.nut)
- [Collect XML children by element name](examples/xml_children.nut)
- [Select HTML nodes with CSS selectors](examples/gumbo_query.nut)
