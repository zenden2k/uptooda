from pathlib import Path

from mkdocs.plugins import event_priority
from mkdocs.structure.files import File


@event_priority(-110)
def on_files(files, config):
    """Use Russian screenshots until English ones exist."""
    docs_dir = Path(config.docs_dir)
    if config.theme.locale.language == "en":
        for screenshot in sorted((docs_dir / "ru" / "Pics").glob("*.png")):
            uri = f"en/Pics/{screenshot.name}"
            if files.get_file_from_path(uri) is None:
                image = File.generated(config, uri, abs_src_path=str(screenshot))
                image.dest_uri = f"Pics/{screenshot.name}"
                files.append(image)
    return files
