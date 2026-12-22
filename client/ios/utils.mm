/*
 * utils.mm, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include "utils.h"

#import <AuthenticationServices/AuthenticationServices.h>
#import <UIKit/UIKit.h>

@interface VCMIWebAuthenticationPresenter : NSObject <ASWebAuthenticationPresentationContextProviding>
@end

@implementation VCMIWebAuthenticationPresenter
- (ASPresentationAnchor)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession *)session API_AVAILABLE(ios(13.0))
{
	return UIApplication.sharedApplication.keyWindow;
}
@end

namespace
{
UIActivityIndicatorView *indicator;

// session is cancelled if it is not retained while it is shown
ASWebAuthenticationSession *webAuthenticationSession;
VCMIWebAuthenticationPresenter *webAuthenticationPresenter;
}

namespace iOS_utils
{
double screenScale()
{
	return UIScreen.mainScreen.nativeScale;
}

void showLoadingIndicator()
{
	NSCAssert(!indicator, @"activity indicator must be hidden before attempting to show it again");
	indicator = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleWhiteLarge];
	[indicator startAnimating];

	auto mainView = UIApplication.sharedApplication.keyWindow.rootViewController.view;
	mainView.userInteractionEnabled = NO;
	[mainView addSubview:indicator];
	indicator.center = {CGRectGetMidX(mainView.bounds), CGRectGetMidY(mainView.bounds)};
}

void hideLoadingIndicator()
{
	indicator.superview.userInteractionEnabled = YES;
	[indicator stopAnimating];
	[indicator removeFromSuperview];
	indicator = nil;
}

void hapticFeedback()
{
    auto hapticGen = [[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
    [hapticGen impactOccurred];
}

void openWebAuthenticationSession(const std::string & url)
{
	NSURL *nsUrl = [NSURL URLWithString:@(url.c_str())];
	dispatch_async(dispatch_get_main_queue(), ^{
		[webAuthenticationSession cancel];
		webAuthenticationSession = [[ASWebAuthenticationSession alloc] initWithURL:nsUrl callbackURLScheme:@"vcmi" completionHandler:^(NSURL *callbackURL, NSError *error) {
			// result of sign-in arrives via lobby connection, not via callback URL
			webAuthenticationSession = nil;
		}];
		if(@available(iOS 13.0, *))
		{
			webAuthenticationPresenter = [VCMIWebAuthenticationPresenter new];
			webAuthenticationSession.presentationContextProvider = webAuthenticationPresenter;
		}
		[webAuthenticationSession start];
	});
}
}
