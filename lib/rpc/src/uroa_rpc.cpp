/**
 * @file uroa_rpc.cpp
 * @brief 左右対称なRPC共通基盤の実装予定位置。現在はヘッダーの読込みだけを置く。
 * @details Rpc・ByteSender・ByteReceiver・RpcDeadlineには関数本体を追加していない。
 * 既存アプリの通信・機器・VMとの接続も変更しない。
 */
#include "uroa_rpc.h"
#include "byte_sender.h"
#include "byte_receiver.h"
#include "rpc_deadline.h"
