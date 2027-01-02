#!/usr/bin/env python3
"""Verify Android phone and headset manifest permissions for HTTP, multiplayer, and Mic."""
import importlib.util
import sys
import types
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
spec = importlib.util.spec_from_file_location('b2d_android', ROOT / 'tools' / 'android.py')
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)


def make_args(network=False, internet=False, mic=False):
    return types.SimpleNamespace(
        id='org.example.check',
        number=1,
        version='1.0',
        name='Check',
        portrait=False,
        env=[],
        network=network,
        internet=internet,
        mic=mic,
    )


def check():
    # Plain game gets neither INTERNET nor RECORD_AUDIO.
    p = mod.detect_permissions('                 U malloc\n                 U SDL_CreateWindow\n')
    assert p == {'network': False, 'internet': False, 'mic': False}, p
    phone = mod.manifest(make_args(**p))
    headset = mod.headset_manifest(make_args(**p))
    assert 'android.permission.INTERNET' not in phone
    assert 'android.permission.RECORD_AUDIO' not in phone
    assert 'android.permission.INTERNET' not in headset
    assert 'android.permission.RECORD_AUDIO' not in headset

    # HTTP-only game gets INTERNET independently of multiplayer (no recvmmsg).
    p = mod.detect_permissions('                 U getaddrinfo\n                 U connect\n')
    assert p == {'network': False, 'internet': True, 'mic': False}, p
    phone = mod.manifest(make_args(**p))
    headset = mod.headset_manifest(make_args(**p))
    assert 'android.permission.INTERNET' in phone
    assert 'android.permission.CHANGE_WIFI_MULTICAST_STATE' not in phone
    assert 'android.permission.WAKE_LOCK' not in phone
    assert 'android.permission.INTERNET' in headset
    assert 'android.permission.CHANGE_WIFI_MULTICAST_STATE' not in headset

    # Multiplayer game gets INTERNET, multicast, and wake lock.
    p = mod.detect_permissions('                 U recvmmsg\n                 U getaddrinfo\n')
    assert p == {'network': True, 'internet': True, 'mic': False}, p
    phone = mod.manifest(make_args(**p))
    headset = mod.headset_manifest(make_args(**p))
    for perm in ('INTERNET', 'CHANGE_WIFI_MULTICAST_STATE', 'WAKE_LOCK'):
        assert f'android.permission.{perm}' in phone
        assert f'android.permission.{perm}' in headset

    # Game using Mic gets RECORD_AUDIO on both phone and headset manifests.
    p = mod.detect_permissions('                 U SDL_OpenAudioDeviceStream\n')
    assert p == {'network': False, 'internet': False, 'mic': True}, p
    phone = mod.manifest(make_args(**p))
    headset = mod.headset_manifest(make_args(**p))
    assert 'android.permission.RECORD_AUDIO' in phone
    assert 'android.hardware.microphone' in phone
    assert 'android.permission.RECORD_AUDIO' in headset
    assert 'android.hardware.microphone' in headset

    # Optional Android platform services (billing, ads, notifications).
    svc_args = make_args()
    svc_args.billing = True
    svc_args.ads = True
    svc_args.notifications = True
    svc_phone = mod.manifest(svc_args)
    assert 'com.android.vending.BILLING' in svc_phone
    assert 'com.google.android.gms.permission.AD_ID' in svc_phone
    assert 'android.permission.INTERNET' in svc_phone
    assert 'android.permission.POST_NOTIFICATIONS' in svc_phone

    print('android manifest checks passed')


if __name__ == '__main__':
    check()
