# platform

[English](README.md)

実機を使わない source・生成物・compile の契約の検査を置きます。
今の入口は test_source_locks.py で、固定した source の一覧と hash をオフラインで確かめます。
upstream の由来、API の互換、CH32 での compile、実機の動作を保証するものではありません。

toolchain が要る検査を足すときは、その前提を明示します。
生成物の確認と通常の試験はリポジトリを変えず、build は隔離した作業領域に出します。
