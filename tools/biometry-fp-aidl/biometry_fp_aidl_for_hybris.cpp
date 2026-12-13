/*
 * biometry_fp_aidl_for_hybris.cpp - libbiometry_fp_api.so for AIDL fingerprint HALs
 *
 * biometryd (Ubuntu Touch) loads libbiometry_fp_api.so through libhybris and
 * calls the u_hardware_biometry_* C API (include/biometry/hardware/biometry.h).
 * The upstream implementation (biometryd android/hybris/
 * biometry_fp_hidl_for_hybris.cpp, Erfan Abdi, LGPL-3.0) talks to the HIDL
 * IBiometricsFingerprint@2.1 HAL. Android 12+ devices such as the Pixel Fold
 * (felix, FPC sensor) only have the AIDL HAL
 * android.hardware.biometrics.fingerprint.IFingerprint/default; this file
 * implements the same C API on top of it, with the AIDL gatekeeper HAL for the
 * enrolment auth token (same "default_password" approach as upstream).
 *
 * Copyright (c) 2026 Sandro Rei. Based on biometry_fp_hidl_for_hybris.cpp,
 * Copyright (c) 2020 UBports Foundation Ltd.
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License version 3 as
 * published by the Free Software Foundation.
 */
#include <biometry/hardware/biometry.h>

#include <aidl/android/hardware/biometrics/fingerprint/BnSessionCallback.h>
#include <aidl/android/hardware/biometrics/fingerprint/IFingerprint.h>
#include <aidl/android/hardware/biometrics/fingerprint/ISession.h>
#include <aidl/android/hardware/gatekeeper/IGatekeeper.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <log/log.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

#undef LOG_TAG
#define LOG_TAG "biometry_fp_aidl"

namespace fp = aidl::android::hardware::biometrics::fingerprint;
namespace common = aidl::android::hardware::biometrics::common;
namespace km = aidl::android::hardware::keymaster;
namespace gk = aidl::android::hardware::gatekeeper;

static const char *kFingerprintService = "android.hardware.biometrics.fingerprint.IFingerprint/default";
static const char *kGatekeeperService = "android.hardware.gatekeeper.IGatekeeper/default";
static const uint64_t kDeviceId = 1;

struct UHardwareBiometryCallback_ {
    UHardwareBiometryParams p;
};

static UHardwareBiometryCallback hybris_fp_instance_cb = nullptr;

#define CB(name) (hybris_fp_instance_cb && hybris_fp_instance_cb->p.name)
#define CTX (hybris_fp_instance_cb->p.context)

struct UHardwareBiometry_ {
    std::shared_ptr<fp::IFingerprint> hal;
    std::shared_ptr<fp::ISession> session;
    std::shared_ptr<common::ICancellationSignal> cancel;
    int32_t sensorId = 0;
    int32_t user = 0;

    /* answers of the asynchronous session calls */
    std::mutex m;
    std::condition_variable cv;
    bool haveChallenge = false;
    int64_t challenge = 0;
    bool haveAuthId = false;
    int64_t authId = 0;
    bool removeAllPending = false;   /* remove(gid, 0): enumerate, then remove the list */

    /* the HAL is looked up in a background thread, so that biometryd can
     * register on D-Bus at once (lomiri only checks Biometryd.available when
     * it starts, and the felix HAL comes up ~30 s after boot) */
    bool halReady = false;

    bool init();
    bool waitReady(int ms);
    bool openSession(int32_t userId);
};

static UHardwareBiometry hybris_fp_instance = nullptr;

/* ---- AIDL -> biometryd value mapping ----------------------------------- */

static int acquiredToU(fp::AcquiredInfo info)
{
    switch (info) {
    case fp::AcquiredInfo::GOOD: return ACQUIRED_GOOD;
    case fp::AcquiredInfo::PARTIAL: return ACQUIRED_PARTIAL;
    case fp::AcquiredInfo::INSUFFICIENT: return ACQUIRED_INSUFFICIENT;
    case fp::AcquiredInfo::SENSOR_DIRTY: return ACQUIRED_IMAGER_DIRTY;
    case fp::AcquiredInfo::TOO_SLOW: return ACQUIRED_TOO_SLOW;
    case fp::AcquiredInfo::TOO_FAST: return ACQUIRED_TOO_FAST;
    case fp::AcquiredInfo::VENDOR: return ACQUIRED_VENDOR;
    default: return -1;   /* START, TOO_DARK, ... have no HIDL equivalent */
    }
}

static int errorToU(fp::Error error)
{
    switch (error) {
    case fp::Error::HW_UNAVAILABLE: return ERROR_HW_UNAVAILABLE;
    case fp::Error::UNABLE_TO_PROCESS: return ERROR_UNABLE_TO_PROCESS;
    case fp::Error::TIMEOUT: return ERROR_TIMEOUT;
    case fp::Error::NO_SPACE: return ERROR_NO_SPACE;
    case fp::Error::CANCELED: return ERROR_CANCELED;
    case fp::Error::UNABLE_TO_REMOVE: return ERROR_UNABLE_TO_REMOVE;
    case fp::Error::VENDOR: return ERROR_VENDOR;
    default: return ERROR_UNABLE_TO_PROCESS;
    }
}

static UHardwareBiometryRequestStatus statusToU(const ndk::ScopedAStatus &st)
{
    if (st.isOk())
        return SYS_OK;
    ALOGE("binder call failed: %s", st.getDescription().c_str());
    return SYS_UNKNOWN;
}

/* ---- ISessionCallback -------------------------------------------------- */

class SessionCallback : public fp::BnSessionCallback {
  public:
    explicit SessionCallback(UHardwareBiometry owner) : owner_(owner) {}

    ndk::ScopedAStatus onChallengeGenerated(int64_t challenge) override
    {
        std::lock_guard<std::mutex> l(owner_->m);
        owner_->challenge = challenge;
        owner_->haveChallenge = true;
        owner_->cv.notify_all();
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onChallengeRevoked(int64_t) override { return ndk::ScopedAStatus::ok(); }

    ndk::ScopedAStatus onAcquired(fp::AcquiredInfo info, int32_t vendorCode) override
    {
        int u = acquiredToU(info);
        if (u >= 0 && CB(acquired_cb))
            hybris_fp_instance_cb->p.acquired_cb(kDeviceId, u, vendorCode, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onError(fp::Error error, int32_t vendorCode) override
    {
        ALOGI("onError %d vendor %d", (int) error, vendorCode);
        if (CB(error_cb))
            hybris_fp_instance_cb->p.error_cb(kDeviceId, errorToU(error), vendorCode, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onEnrollmentProgress(int32_t enrollmentId, int32_t remaining) override
    {
        ALOGI("onEnrollmentProgress id %d remaining %d", enrollmentId, remaining);
        if (CB(enrollresult_cb))
            hybris_fp_instance_cb->p.enrollresult_cb(kDeviceId, enrollmentId, owner_->user, remaining, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onAuthenticationSucceeded(int32_t enrollmentId, const km::HardwareAuthToken &) override
    {
        ALOGI("onAuthenticationSucceeded id %d", enrollmentId);
        if (CB(authenticated_cb))
            hybris_fp_instance_cb->p.authenticated_cb(kDeviceId, enrollmentId, owner_->user, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onAuthenticationFailed() override
    {
        /* HIDL reported a rejected finger as onAuthenticated with fingerId 0 */
        if (CB(authenticated_cb))
            hybris_fp_instance_cb->p.authenticated_cb(kDeviceId, 0, owner_->user, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onLockoutTimed(int64_t) override { return lockout(); }
    ndk::ScopedAStatus onLockoutPermanent() override { return lockout(); }
    ndk::ScopedAStatus onLockoutCleared() override { return ndk::ScopedAStatus::ok(); }
    ndk::ScopedAStatus onInteractionDetected() override { return ndk::ScopedAStatus::ok(); }

    ndk::ScopedAStatus onEnrollmentsEnumerated(const std::vector<int32_t> &ids) override
    {
        if (owner_->removeAllPending) {
            owner_->removeAllPending = false;
            if (!ids.empty() && owner_->session)
                owner_->session->removeEnrollments(ids);
            else if (CB(removed_cb))
                hybris_fp_instance_cb->p.removed_cb(kDeviceId, 0, owner_->user, 0, CTX);
            return ndk::ScopedAStatus::ok();
        }
        if (!CB(enumerate_cb))
            return ndk::ScopedAStatus::ok();
        if (ids.empty())
            hybris_fp_instance_cb->p.enumerate_cb(kDeviceId, 0, owner_->user, 0, CTX);
        for (size_t i = 0; i < ids.size(); i++)
            hybris_fp_instance_cb->p.enumerate_cb(kDeviceId, ids[i], owner_->user, ids.size() - i - 1, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onEnrollmentsRemoved(const std::vector<int32_t> &ids) override
    {
        if (!CB(removed_cb))
            return ndk::ScopedAStatus::ok();
        if (ids.empty())
            hybris_fp_instance_cb->p.removed_cb(kDeviceId, 0, owner_->user, 0, CTX);
        for (size_t i = 0; i < ids.size(); i++)
            hybris_fp_instance_cb->p.removed_cb(kDeviceId, ids[i], owner_->user, ids.size() - i - 1, CTX);
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus onAuthenticatorIdRetrieved(int64_t id) override
    {
        std::lock_guard<std::mutex> l(owner_->m);
        owner_->authId = id;
        owner_->haveAuthId = true;
        owner_->cv.notify_all();
        return ndk::ScopedAStatus::ok();
    }
    ndk::ScopedAStatus onAuthenticatorIdInvalidated(int64_t) override { return ndk::ScopedAStatus::ok(); }
    ndk::ScopedAStatus onSessionClosed() override { return ndk::ScopedAStatus::ok(); }

  private:
    ndk::ScopedAStatus lockout()
    {
        if (CB(error_cb))
            hybris_fp_instance_cb->p.error_cb(kDeviceId, ERROR_LOCKOUT, 0, CTX);
        return ndk::ScopedAStatus::ok();
    }

    UHardwareBiometry owner_;
};

/* ---- HAL / session ----------------------------------------------------- */

bool UHardwareBiometry_::init()
{
    ndk::SpAIBinder b(AServiceManager_checkService(kFingerprintService));
    hal = fp::IFingerprint::fromBinder(b);
    if (!hal)
        return false;

    std::vector<fp::SensorProps> props;
    auto st = hal->getSensorProps(&props);
    if (!st.isOk() || props.empty()) {
        ALOGE("getSensorProps failed");
        return false;
    }
    sensorId = props[0].commonProps.sensorId;
    ALOGI("fingerprint sensor %d", sensorId);
    return true;
}

bool UHardwareBiometry_::waitReady(int ms)
{
    std::unique_lock<std::mutex> l(m);
    cv.wait_for(l, std::chrono::milliseconds(ms), [this] { return halReady; });
    return halReady;
}

bool UHardwareBiometry_::openSession(int32_t userId)
{
    if (!waitReady(2000)) {
        ALOGW("fingerprint HAL not ready yet");
        return false;
    }
    if (session && user == userId)
        return true;
    if (session) {
        session->close();
        session.reset();
    }
    auto cb = ndk::SharedRefBase::make<SessionCallback>(this);
    auto st = hal->createSession(sensorId, userId, cb, &session);
    if (!st.isOk() || !session) {
        ALOGE("createSession(%d, %d) failed: %s", sensorId, userId, st.getDescription().c_str());
        session.reset();
        return false;
    }
    user = userId;
    return true;
}

static int64_t generateChallenge(UHardwareBiometry self)
{
    std::unique_lock<std::mutex> l(self->m);
    self->haveChallenge = false;
    l.unlock();
    if (!self->session->generateChallenge().isOk())
        return 0;
    l.lock();
    self->cv.wait_for(l, std::chrono::seconds(3), [self] { return self->haveChallenge; });
    return self->haveChallenge ? self->challenge : 0;
}

/* Gatekeeper enrol + verify of a fixed password gives a HardwareAuthToken
 * for the challenge (same approach as the upstream HIDL bridge). */
static bool authToken(int32_t uid, int64_t challenge, km::HardwareAuthToken *out)
{
    ndk::SpAIBinder b(AServiceManager_checkService(kGatekeeperService));
    auto gkHal = gk::IGatekeeper::fromBinder(b);
    if (!gkHal) {
        ALOGE("no gatekeeper service");
        return false;
    }
    const std::string pw = "default_password";
    std::vector<uint8_t> password(pw.begin(), pw.end());
    gk::GatekeeperEnrollResponse er;
    auto st = gkHal->enroll(uid, {}, {}, password, &er);
    if (!st.isOk() || er.statusCode < 0) {
        ALOGE("gatekeeper enroll failed (%d)", er.statusCode);
        return false;
    }
    gk::GatekeeperVerifyResponse vr;
    st = gkHal->verify(uid, challenge, er.data, password, &vr);
    if (!st.isOk() || vr.statusCode < 0) {
        ALOGE("gatekeeper verify failed (%d)", vr.statusCode);
        return false;
    }
    const auto &t = vr.hardwareAuthToken;    /* keymint type -> keymaster type */
    out->challenge = t.challenge;
    out->userId = t.userId;
    out->authenticatorId = t.authenticatorId;
    out->authenticatorType = static_cast<km::HardwareAuthenticatorType>(t.authenticatorType);
    out->timestamp.milliSeconds = t.timestamp.milliSeconds;
    out->mac = t.mac;
    return true;
}

/* ---- C API ------------------------------------------------------------- */

UHardwareBiometry u_hardware_biometry_new()
{
    if (hybris_fp_instance)
        return nullptr;

    ABinderProcess_setThreadPoolMaxThreadCount(2);
    ABinderProcess_startThreadPool();

    auto *self = new UHardwareBiometry_();
    /* return at once and wait for the HAL in the background: the felix HAL
     * comes up ~30 s after boot, and biometryd only registers on D-Bus once
     * this function returns */
    std::thread([self] {
        for (int i = 0; !self->init(); i++) {
            if (i == 0 || i % 60 == 0)
                ALOGI("waiting for %s", kFingerprintService);
            ::usleep(i < 300 ? 200 * 1000 : 1000 * 1000);
        }
        std::lock_guard<std::mutex> l(self->m);
        self->halReady = true;
        self->cv.notify_all();
    }).detach();
    return hybris_fp_instance = self;
}

uint64_t u_hardware_biometry_setNotify(UHardwareBiometry self, UHardwareBiometryParams *params)
{
    delete hybris_fp_instance_cb;
    hybris_fp_instance_cb = new UHardwareBiometryCallback_{*params};
    (void) self;         /* the session is opened by the first request */
    return kDeviceId;
}

uint64_t u_hardware_biometry_preEnroll(UHardwareBiometry self)
{
    if (!self->openSession(self->user))
        return 0;
    return (uint64_t) generateChallenge(self);
}

UHardwareBiometryRequestStatus u_hardware_biometry_enroll(UHardwareBiometry self, uint32_t gid, uint32_t timeoutSec, uint32_t uid)
{
    (void) timeoutSec;   /* the AIDL HAL has no enrolment timeout */
    if (!self->openSession(gid))
        return SYS_UNKNOWN;
    int64_t challenge = generateChallenge(self);
    if (!challenge) {
        ALOGE("no challenge");
        return SYS_UNKNOWN;
    }
    km::HardwareAuthToken hat;
    if (!authToken(uid, challenge, &hat))
        return SYS_EACCES;
    self->cancel.reset();
    return statusToU(self->session->enroll(hat, &self->cancel));
}

UHardwareBiometryRequestStatus u_hardware_biometry_postEnroll(UHardwareBiometry self)
{
    if (!self->session)
        return SYS_UNKNOWN;
    return statusToU(self->session->revokeChallenge(self->challenge));
}

uint64_t u_hardware_biometry_getAuthenticatorId(UHardwareBiometry self)
{
    if (!self->openSession(self->user))
        return 0;
    std::unique_lock<std::mutex> l(self->m);
    self->haveAuthId = false;
    l.unlock();
    if (!self->session->getAuthenticatorId().isOk())
        return 0;
    l.lock();
    self->cv.wait_for(l, std::chrono::seconds(3), [self] { return self->haveAuthId; });
    return self->haveAuthId ? (uint64_t) self->authId : 0;
}

UHardwareBiometryRequestStatus u_hardware_biometry_cancel(UHardwareBiometry self)
{
    if (!self->cancel)
        return SYS_OK;
    auto st = self->cancel->cancel();
    self->cancel.reset();
    return statusToU(st);
}

UHardwareBiometryRequestStatus u_hardware_biometry_enumerate(UHardwareBiometry self)
{
    if (!self->openSession(self->user))
        return SYS_UNKNOWN;
    return statusToU(self->session->enumerateEnrollments());
}

UHardwareBiometryRequestStatus u_hardware_biometry_remove(UHardwareBiometry self, uint32_t gid, uint32_t fid)
{
    if (!self->openSession(gid))
        return SYS_UNKNOWN;
    if (fid == 0) {
        /* fid 0 = all fingers (HIDL semantics): enumerate, then remove the list */
        self->removeAllPending = true;
        return statusToU(self->session->enumerateEnrollments());
    }
    return statusToU(self->session->removeEnrollments({(int32_t) fid}));
}

UHardwareBiometryRequestStatus u_hardware_biometry_setActiveGroup(UHardwareBiometry self, uint32_t gid, char *storePath)
{
    (void) storePath;    /* the AIDL HAL keeps its own template storage per user */
    return self->openSession(gid) ? SYS_OK : SYS_UNKNOWN;
}

UHardwareBiometryRequestStatus u_hardware_biometry_authenticate(UHardwareBiometry self, uint64_t operationId, uint32_t gid)
{
    if (!self->openSession(gid))
        return SYS_UNKNOWN;
    self->cancel.reset();
    return statusToU(self->session->authenticate((int64_t) operationId, &self->cancel));
}
