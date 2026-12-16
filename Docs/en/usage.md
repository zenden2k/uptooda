# Usage

## Wizard pages

When you start Uptooda, its main window opens the image wizard. The wizard guides you through each step. Use **Next** and **Back** to move between pages.

### 1. Welcome page

![Uptooda welcome page](Pics/main_window.png)

The welcome page lists the actions Uptooda can perform.

### 2. Import video page

![Video import page](Pics/video_grabber.png)

Choose **Import video** on the welcome page, then select a file to open the frame extraction page. Specify how many frames to extract. Uptooda chooses the frames automatically. Save them as separate PNG files or combine them into one image.

### 3. Image list page

![Selected images](Pics/image_list.png)

The wizard lists the images and other files you selected or imported for upload. Add or remove files, or edit images using the built-in editor or an external editor.

### 4. Image settings and host selection

![Image settings and host selection](Pics/select_server.png)

Set the image width and height, output format, and compression quality. If needed, enable thumbnail generation and choose the thumbnail options.

Select one host for images and another for other files, such as documents, archives, or applications.

### 5. Upload page

The final page sends your files to the remote host. It displays the current upload progress and speed and generates HTML or BBCode for websites and forums as files finish uploading.

![Upload page](Pics/upload_page.png)

![Upload results](Pics/result_code.png)

## Screenshots

![Screenshot dialog](Pics/screenshot_dlg.png)

Uptooda can capture:

- **The entire screen.**
- **The active window** you were using before opening Uptooda.
- **A rectangular or freeform region** selected with the mouse.
- **A control** selected with the mouse, such as a window, part of a window, button, panel, or text field.
- **A selected window** at the top level, chosen with the mouse.

You can set a delay in seconds for full-screen and active-window captures.

### Selecting a screen region with the mouse (legacy method)

To select a rectangle, press the left mouse button at one corner, drag to the diagonally opposite corner, and release the button. The colored outline resizes as you drag. Press **Escape** to cancel the capture.

To select a freeform region, hold down the left mouse button and draw the outline. The outline can cross itself.

To select a control or top-level window, click it once with the left mouse button. Uptooda highlights available targets as you move the pointer.

#### Selecting multiple regions

Multiple selection works with the legacy rectangular selection and with control or window selection.

Hold **Shift** while selecting a region to add another region to the selection. Hold **Ctrl** while selecting a region to exclude a region from the capture.

#### Drawing during legacy region selection

Draw on the screenshot with the right mouse button. Hold **Shift** for a horizontal or vertical line. Press the middle mouse button to change the color. Use `[` and `]` to decrease or increase the line width.

## Host selection dialog {#serverlist}

![Host list](Pics/server_list.png)

Filter the host table by type or name. The table shows the maximum upload size, storage duration in days, supported formats, and whether the host supports accounts.

Slash-separated values apply to different account types. The first is for anonymous users, the second is for registered users, and the third can apply to a premium account, depending on the host.

**Storage duration.** The **∞** symbol indicates unlimited storage. When a number of days is marked **⤓**, the host removes the file that many days after it was last downloaded or viewed.
