"""The local wallpaper catalogue. Only the explicit download command uses the network."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import gi

gi.require_version('GdkPixbuf', '2.0')
from gi.repository import GdkPixbuf

ROOT = Path(__file__).resolve().parent
WALL = ROOT / 'wallpapers'
SCENES = {
    'chihiro043': ('千与千寻', '海上列车', 'light'),
    'totoro041': ('龙猫', '田野与积云', 'light'),
    'howl049': ('哈尔的移动城堡', '云中城堡', 'light'),
    'totoro001': ('龙猫', '夏日乡间小屋', 'light'),
    'majo038': ('魔女宅急便', '海边草坡', 'light'),
    'majo011': ('魔女宅急便', '琪琪夜飞', 'dark'),
    'totoro029': ('龙猫', '雨夜等车', 'dark'),
    'howl011': ('哈尔的移动城堡', '暮色中的移动城堡', 'dark'),
    'chihiro011': ('千与千寻', '夜幕中的汤屋', 'dark'),
    'chihiro041': ('千与千寻', '水中铁轨与无脸男', 'dark'),
}
DEFAULTS = {'light': 'chihiro043', 'dark': 'majo011'}


def image_path(key):
    return WALL / (key + '.jpg')


def validate(path):
    if not path.is_file() or path.stat().st_size < 30000:
        raise ValueError(f'未下载完整：{path.name}')
    with path.open('rb') as fh:
        fh.seek(-2, os.SEEK_END)
        if fh.read() != b'\xff\xd9':
            raise ValueError(f'JPEG 未下载完整：{path.name}')
    pic = GdkPixbuf.Pixbuf.new_from_file(str(path))
    if (pic.get_width(), pic.get_height()) != (1920, 1038):
        raise ValueError(f'图片尺寸不符：{path.name}')


def download(key):
    target = image_path(key)
    try:
        validate(target)
        return
    except Exception:
        pass
    part = target.with_suffix('.part')
    print('正在下载', key, flush=True)
    subprocess.run(['curl', '--fail', '--location', '--silent', '--show-error',
                    '--proto', '=https', '--retry', '2', '--connect-timeout', '15',
                    '--max-time', '150', '-o', str(part),
                    f'https://www.ghibli.jp/gallery/{key}.jpg'], check=True)
    validate(part)
    part.replace(target)


if __name__ == '__main__':
    WALL.mkdir(exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
        list(pool.map(download, SCENES))
    print(f'已验证 {len(SCENES)} 张 1920 × 1038 壁纸。')
