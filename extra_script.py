import subprocess

def get_git_version():
    try:
        version = subprocess.check_output(
            ['git', 'describe', '--always', '--dirty'],
            stderr=subprocess.DEVNULL
        ).decode().strip()
        return version
    except Exception:
        return "unknown"

def before_build(processor, config, env, **kwargs):
    version = get_git_version()
    env.Append(CPPDEFINES=[
        ("GIT_VERSION", f'"{version}"'),
        ("FW_BUILD_TIME", f'"{__import__("datetime").datetime.now().isoformat(timespec="seconds")}"')
    ])

