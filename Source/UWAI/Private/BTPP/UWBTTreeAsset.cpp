// Copyright NALWorlds Team. All Rights Reserved.

#include "BTPP/UWBTTreeAsset.h"
#include "UWAI.h"

/**
 * Minimal dependency-free XML parser for behavior-tree definitions.
 *
 * Grammar (a strict subset of XML — enough for tree topology + key/value attrs):
 *
 *    document    ::= prolog? element
 *    prolog      ::= '<?' ... '?>'
 *    element     ::= '<' name (S attribute)* S? ( '/>' | '>' content '</' name '>' )
 *    content     ::= element*    (text content is ignored)
 *    attribute   ::= name '=' ( '"' value '"' | "'" value "'" )
 *
 * Whitespace and XML comments (<!-- ... -->) are skipped.
 * No support for CDATA / namespaces / entities other than the standard 5
 * (&amp; &lt; &gt; &quot; &apos;) — sufficient for BT definitions.
 *
 * Implementation strategy: hand-rolled recursive-descent parser over an index
 * into the input string. On error, returns false and populates OutError with
 * a short message that includes the offending line.
 */
namespace UWBTXML
{
	struct FParseCtx
	{
		const FString* Src = nullptr;
		int32 Pos = 0;
		FString Error;

		bool AtEnd() const { return !Src || Pos >= Src->Len(); }
		TCHAR Peek(int32 Offset = 0) const { return Src->GetCharArray()[Pos + Offset]; }
		bool Match(const TCHAR* Lit)
		{
			const int32 Len = FCString::Strlen(Lit);
			if (Pos + Len > Src->Len()) return false;
			for (int32 i = 0; i < Len; ++i)
			{
				if ((*Src)[Pos + i] != Lit[i]) return false;
			}
			Pos += Len;
			return true;
		}
		void SkipWS()
		{
			while (!AtEnd())
			{
				const TCHAR C = (*Src)[Pos];
				if (FChar::IsWhitespace(C)) { ++Pos; continue; }
				// XML comment
				if (C == TEXT('<') && Pos + 3 < Src->Len()
					&& (*Src)[Pos+1] == TEXT('!')
					&& (*Src)[Pos+2] == TEXT('-')
					&& (*Src)[Pos+3] == TEXT('-'))
				{
					Pos += 4;
					while (!AtEnd())
					{
						if (Pos + 2 < Src->Len()
							&& (*Src)[Pos] == TEXT('-')
							&& (*Src)[Pos+1] == TEXT('-')
							&& (*Src)[Pos+2] == TEXT('>'))
						{
							Pos += 3;
							break;
						}
						++Pos;
					}
					continue;
				}
				break;
			}
		}
		bool ReadName(FString& Out)
		{
			const int32 Start = Pos;
			while (!AtEnd())
			{
				const TCHAR C = (*Src)[Pos];
				if (FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-') || C == TEXT('.') || C == TEXT(':'))
				{
					++Pos;
				}
				else break;
			}
			if (Pos == Start) return false;
			Out = Src->Mid(Start, Pos - Start);
			return true;
		}
		bool ReadAttrValue(FString& Out)
		{
			if (AtEnd()) return false;
			const TCHAR Quote = (*Src)[Pos];
			if (Quote != TEXT('"') && Quote != TEXT('\'')) return false;
			++Pos;
			const int32 Start = Pos;
			while (!AtEnd() && (*Src)[Pos] != Quote) ++Pos;
			if (AtEnd()) return false;
			Out = Src->Mid(Start, Pos - Start);
			++Pos; // consume closing quote
			// Decode the five standard XML entities.
			Out.ReplaceInline(TEXT("&lt;"),   TEXT("<"));
			Out.ReplaceInline(TEXT("&gt;"),   TEXT(">"));
			Out.ReplaceInline(TEXT("&quot;"), TEXT("\""));
			Out.ReplaceInline(TEXT("&apos;"), TEXT("'"));
			Out.ReplaceInline(TEXT("&amp;"),  TEXT("&"));
			return true;
		}
		void Fail(const TCHAR* Msg)
		{
			// Report 1-based line + offset for nicer diagnostics.
			int32 Line = 1, Col = 1;
			for (int32 i = 0; i < FMath::Min(Pos, Src->Len()); ++i)
			{
				if ((*Src)[i] == TEXT('\n')) { ++Line; Col = 1; }
				else ++Col;
			}
			Error = FString::Printf(TEXT("XML parse error at line %d col %d: %s"), Line, Col, Msg);
		}
	};

	static bool ParseElement(FParseCtx& Ctx, FUWBTNodeConfig& OutNode);

	static bool ParseElement(FParseCtx& Ctx, FUWBTNodeConfig& OutNode)
	{
		Ctx.SkipWS();
		if (Ctx.AtEnd() || Ctx.Peek() != TEXT('<')) { Ctx.Fail(TEXT("expected '<'")); return false; }
		++Ctx.Pos;

		FString TagName;
		if (!Ctx.ReadName(TagName)) { Ctx.Fail(TEXT("expected element name")); return false; }
		OutNode.NodeClass = *TagName;
		if (OutNode.NodeID.IsNone())
		{
			OutNode.NodeID = *FString::Printf(TEXT("%s_%d"), *TagName, Ctx.Pos);
		}

		// Attributes
		while (true)
		{
			Ctx.SkipWS();
			if (Ctx.AtEnd()) { Ctx.Fail(TEXT("unexpected EOF in tag")); return false; }
			const TCHAR C = Ctx.Peek();
			if (C == TEXT('/') || C == TEXT('>')) break;

			FString AttrName;
			if (!Ctx.ReadName(AttrName)) { Ctx.Fail(TEXT("expected attribute name")); return false; }
			Ctx.SkipWS();
			if (Ctx.AtEnd() || Ctx.Peek() != TEXT('=')) { Ctx.Fail(TEXT("expected '='")); return false; }
			++Ctx.Pos;
			Ctx.SkipWS();
			FString AttrValue;
			if (!Ctx.ReadAttrValue(AttrValue)) { Ctx.Fail(TEXT("expected attribute value")); return false; }

			if (AttrName.Equals(TEXT("id"), ESearchCase::IgnoreCase))
			{
				OutNode.NodeID = *AttrValue;
			}
			else
			{
				FUWBTBlackboardEntry Param;
				Param.Key   = *AttrName;
				Param.Value = AttrValue;
				OutNode.Params.Add(MoveTemp(Param));
			}
		}

		Ctx.SkipWS();
		// Self-closing?
		if (Ctx.Match(TEXT("/>")))
		{
			return true;
		}
		if (!Ctx.Match(TEXT(">")))
		{
			Ctx.Fail(TEXT("expected '>'"));
			return false;
		}

		// Child elements until matching close tag.
		while (true)
		{
			Ctx.SkipWS();
			if (Ctx.AtEnd()) { Ctx.Fail(TEXT("unexpected EOF, missing close tag")); return false; }
			if (Ctx.Peek() == TEXT('<'))
			{
				if (Ctx.Pos + 1 < Ctx.Src->Len() && (*Ctx.Src)[Ctx.Pos+1] == TEXT('/'))
				{
					// Close tag.
					Ctx.Pos += 2;
					FString CloseName;
					if (!Ctx.ReadName(CloseName)) { Ctx.Fail(TEXT("expected closing name")); return false; }
					if (!CloseName.Equals(TagName))
					{
						Ctx.Fail(*FString::Printf(TEXT("mismatched close tag '%s' vs '%s'"), *CloseName, *TagName));
						return false;
					}
					Ctx.SkipWS();
					if (!Ctx.Match(TEXT(">"))) { Ctx.Fail(TEXT("expected '>'")); return false; }
					return true;
				}
				// Skip XML comments inline.
				if (Ctx.Pos + 3 < Ctx.Src->Len()
					&& (*Ctx.Src)[Ctx.Pos+1] == TEXT('!'))
				{
					Ctx.SkipWS();
					continue;
				}
				// Nested child element.
				FUWBTNodeConfig Child;
				if (!ParseElement(Ctx, Child)) return false;
				OutNode.Children.Add(MoveTemp(Child));
				continue;
			}
			// Skip raw text content (BT XML carries no payload text).
			++Ctx.Pos;
		}
	}
}

bool UUWBTTreeAsset::FromXML(const FString& XMLContent, FString& OutError)
{
	OutError.Reset();
	RootNode = FUWBTNodeConfig();

	UWBTXML::FParseCtx Ctx;
	Ctx.Src = &XMLContent;
	Ctx.Pos = 0;

	Ctx.SkipWS();
	// Skip optional prolog: <?xml ... ?>
	if (Ctx.Match(TEXT("<?")))
	{
		while (!Ctx.AtEnd() && !Ctx.Match(TEXT("?>")))
		{
			++Ctx.Pos;
		}
	}

	FUWBTNodeConfig Outer;
	if (!UWBTXML::ParseElement(Ctx, Outer))
	{
		OutError = Ctx.Error.IsEmpty() ? TEXT("Unknown XML error.") : Ctx.Error;
		UE_LOG(LogUWAI, Warning, TEXT("UUWBTTreeAsset::FromXML failed: %s"), *OutError);
		return false;
	}

	// Convention: if the outermost element is <Tree>, unwrap to its single child.
	if (Outer.NodeClass == TEXT("Tree"))
	{
		if (Outer.Children.Num() != 1)
		{
			OutError = TEXT("<Tree> must contain exactly one root child node.");
			return false;
		}
		RootNode = MoveTemp(Outer.Children[0]);
	}
	else
	{
		RootNode = MoveTemp(Outer);
	}

	return true;
}

bool UUWBTTreeAsset::FromXMLSimple(const FString& XMLContent)
{
	FString Err;
	return FromXML(XMLContent, Err);
}

FString UUWBTTreeAsset::ToXML() const
{
	FString Out;
	Out += TEXT("<Tree>\n");
	NodeToXML(RootNode, Out, 1);
	Out += TEXT("</Tree>\n");
	return Out;
}

void UUWBTTreeAsset::NodeToXML(const FUWBTNodeConfig& Node, FString& Out, int32 Indent) const
{
	FString Pad;
	for (int32 i = 0; i < Indent; ++i) Pad += TEXT("  ");

	FString AttrStr;
	if (!Node.NodeID.IsNone())
	{
		AttrStr += FString::Printf(TEXT(" id=\"%s\""), *Node.NodeID.ToString());
	}
	for (const FUWBTBlackboardEntry& P : Node.Params)
	{
		FString Escaped = P.Value;
		Escaped.ReplaceInline(TEXT("&"),  TEXT("&amp;"));
		Escaped.ReplaceInline(TEXT("<"),  TEXT("&lt;"));
		Escaped.ReplaceInline(TEXT(">"),  TEXT("&gt;"));
		Escaped.ReplaceInline(TEXT("\""), TEXT("&quot;"));
		AttrStr += FString::Printf(TEXT(" %s=\"%s\""), *P.Key.ToString(), *Escaped);
	}

	const FString TagName = Node.NodeClass.IsNone() ? FString(TEXT("Node")) : Node.NodeClass.ToString();

	if (Node.Children.Num() == 0)
	{
		Out += Pad + FString::Printf(TEXT("<%s%s />\n"), *TagName, *AttrStr);
		return;
	}

	Out += Pad + FString::Printf(TEXT("<%s%s>\n"), *TagName, *AttrStr);
	for (const FUWBTNodeConfig& Child : Node.Children)
	{
		NodeToXML(Child, Out, Indent + 1);
	}
	Out += Pad + FString::Printf(TEXT("</%s>\n"), *TagName);
}
