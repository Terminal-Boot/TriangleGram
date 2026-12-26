#pragma once

#include "base/platform/win/base_windows_wrl.h"
#include "base/platform/win/wrl/wrl_implements_h.h"
#include "webview/webview_data_stream.h"

#include <memory>

namespace Webview {

class DataStreamCOM final
	: public Microsoft::WRL::RuntimeClass<
		Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
		IStream> {
public:
	explicit DataStreamCOM(std::unique_ptr<DataStream> wrapped);
	~DataStreamCOM() = default;

	HRESULT STDMETHODCALLTYPE Read(
		_Out_writes_bytes_to_(cb, *pcbRead)  void *pv,
		_In_  ULONG cb,
		_Out_opt_  ULONG *pcbRead) override;

	HRESULT STDMETHODCALLTYPE Write(
		_In_reads_bytes_(cb)  const void *pv,
		_In_  ULONG cb,
		_Out_opt_  ULONG *pcbWritten) override;

	HRESULT STDMETHODCALLTYPE Seek(
		 LARGE_INTEGER dlibMove,
		 DWORD dwOrigin,
		_Out_opt_  ULARGE_INTEGER *plibNewPosition) override;

	HRESULT STDMETHODCALLTYPE SetSize(
		 ULARGE_INTEGER libNewSize) override;

	HRESULT STDMETHODCALLTYPE CopyTo(
		_In_  IStream *pstm,
		 ULARGE_INTEGER cb,
		_Out_opt_  ULARGE_INTEGER *pcbRead,
		_Out_opt_  ULARGE_INTEGER *pcbWritten) override;

	HRESULT STDMETHODCALLTYPE Commit(
		 DWORD grfCommitFlags) override;

	HRESULT STDMETHODCALLTYPE Revert(void) override;

	HRESULT STDMETHODCALLTYPE LockRegion(
		 ULARGE_INTEGER libOffset,
		 ULARGE_INTEGER cb,
		 DWORD dwLockType) override;

	HRESULT STDMETHODCALLTYPE UnlockRegion(
		 ULARGE_INTEGER libOffset,
		 ULARGE_INTEGER cb,
		 DWORD dwLockType) override;

	HRESULT STDMETHODCALLTYPE Stat(
		 __RPC__out STATSTG *pstatstg,
		 DWORD grfStatFlag) override;

	HRESULT STDMETHODCALLTYPE Clone(
		 __RPC__deref_out_opt IStream **ppstm) override;

private:
	const std::unique_ptr<DataStream> _wrapped;

};

}
